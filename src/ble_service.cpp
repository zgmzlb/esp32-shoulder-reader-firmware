#include "ble_service.h"

#include <Arduino.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>

#if defined(CONFIG_BLUEDROID_ENABLED)
#include <BLE2902.h>
#endif

#include "application_config.h"
#include "book_switch_service.h"
#include "device_config.h"
#include "device_state.h"
#include "json_helpers.h"
#include "settings_store.h"
#include "wifi_service.h"

namespace {

/** @brief Status characteristic used for notifications. */
BLECharacteristic *statusCharacteristic = nullptr;

/** @brief Assembled payload of a fragmented configuration write. */
String configurationAssembly;

/** @brief Zero-based index of the next expected configuration fragment. */
uint8_t nextConfigurationFragment = 0;

/** @brief Total number of fragments in the current configuration write. */
uint8_t configurationFragmentCount = 0;

/**
 * @brief Reassembles an optionally fragmented BLE configuration payload.
 *
 * Wire form: @<zero-based-index>/<total>:<UTF-8 chunk>. A payload without the
 * leading marker is treated as one complete message.
 *
 * @param fragment Fragment received from the BLE characteristic.
 * @param complete Output complete payload when ready becomes true.
 * @param ready Output flag set when the complete payload is available.
 * @return True when the fragment belongs to a valid sequence.
 */
bool assembleConfigurationFragment(const String &fragment, String &complete,
                                   bool &ready) {
  ready = false;
  if (!fragment.startsWith("@")) {
    complete = fragment;
    ready = true;
    return true;
  }
  const int slashPosition = fragment.indexOf('/');
  const int colonPosition = fragment.indexOf(':');
  if (slashPosition < 2 || colonPosition <= slashPosition + 1) {
    configurationAssembly = "";
    nextConfigurationFragment = 0;
    return false;
  }
  const int fragmentIndex = fragment.substring(1, slashPosition).toInt();
  const int fragmentTotal =
      fragment.substring(slashPosition + 1, colonPosition).toInt();
  if (fragmentTotal < 1 ||
      fragmentTotal > application_config::BLE_CONFIGURATION_MAXIMUM_FRAGMENTS ||
      fragmentIndex < 0 || fragmentIndex >= fragmentTotal) {
    configurationAssembly = "";
    nextConfigurationFragment = 0;
    return false;
  }
  if (fragmentIndex == 0) {
    configurationAssembly = "";
    nextConfigurationFragment = 0;
    configurationFragmentCount = static_cast<uint8_t>(fragmentTotal);
  }
  if (fragmentTotal != configurationFragmentCount ||
      fragmentIndex != nextConfigurationFragment ||
      configurationAssembly.length() + fragment.length() - colonPosition - 1 >
          application_config::BLE_CONFIGURATION_MAXIMUM_BYTES) {
    configurationAssembly = "";
    nextConfigurationFragment = 0;
    configurationFragmentCount = 0;
    return false;
  }
  configurationAssembly += fragment.substring(colonPosition + 1);
  ++nextConfigurationFragment;
  if (nextConfigurationFragment == configurationFragmentCount) {
    complete = configurationAssembly;
    ready = true;
    configurationAssembly = "";
    nextConfigurationFragment = 0;
    configurationFragmentCount = 0;
  }
  return true;
}

/**
 * @brief Handles writes to the Wi-Fi configuration characteristic.
 */
class BleConfigurationCallbacks final : public BLECharacteristicCallbacks {
 public:
  /**
   * @brief Parses a configuration write and schedules it for the main loop.
   *
   * @param characteristic Characteristic that received the write.
   */
  void onWrite(BLECharacteristic *characteristic) override {
    const std::string rawValue = characteristic->getValue();
    const String value(rawValue.c_str());
    String payload;
    bool ready = false;
    if (value.isEmpty() ||
        value.length() > application_config::BLE_CONFIGURATION_MAXIMUM_BYTES ||
        !assembleConfigurationFragment(value, payload, ready)) {
      notifyBleStatus("ERROR:CONFIG_SIZE");
      return;
    }
    if (!ready) {
      return;
    }
    const String networkName = extractJsonStringField(value, "ssid");
    const String networkPassword = extractJsonStringField(value, "password");
    const String requestIdentifier =
        extractJsonStringField(value, "requestId");
    if (!payload.startsWith("{") || networkName.isEmpty() ||
        requestIdentifier.isEmpty()) {
      notifyBleStatus("ERROR:CONFIG_FORMAT");
      return;
    }
    if (networkName.length() > 32 || networkPassword.length() > 63) {
      notifyBleStatus("ERROR:CONFIG_VALUE");
      return;
    }
    DeviceState &state = deviceState();
    state.pendingNetworkName = networkName;
    state.pendingNetworkPassword = networkPassword;
    state.pendingNetworkRequestIdentifier = requestIdentifier;
    state.networkConfigurationPending = true;
  }
};

/**
 * @brief Handles writes to the book-control characteristic.
 */
class BleControlCallbacks final : public BLECharacteristicCallbacks {
 public:
  /**
   * @brief Parses a control write and schedules it for the main loop.
   *
   * @param characteristic Characteristic that received the write.
   */
  void onWrite(BLECharacteristic *characteristic) override {
    const std::string rawValue = characteristic->getValue();
    const String value(rawValue.c_str());
    const String type = extractJsonStringField(value, "type");
    const String requestIdentifier =
        extractJsonStringField(value, "requestId");
    if (type == "switch_book" && !requestIdentifier.isEmpty()) {
      DeviceState &state = deviceState();
      state.pendingBookRequestIdentifier = requestIdentifier;
      state.bookChangePending = true;
      state.readingPaused = true;
    } else {
      notifyBleStatus("ERROR:UNKNOWN_CONTROL");
    }
  }
};

}  // namespace

void startBleIdentity() {
  // BLE advertising names are limited to 31 bytes. The device identifier is
  // exposed through the read-only characteristic, so keep the name short.
  const String bleName(application_config::BLE_ADVERTISED_NAME);
  BLEDevice::init(bleName.c_str());
  BLEDevice::setMTU(517);
  BLEServer *server = BLEDevice::createServer();
  BLEService *service =
      server->createService(application_config::BLE_SERVICE_UUID);
  BLECharacteristic *identity = service->createCharacteristic(
      application_config::BLE_DEVICE_ID_CHARACTERISTIC_UUID,
      BLECharacteristic::PROPERTY_READ);
  identity->setValue(READER_DEVICE_ID);
  BLECharacteristic *configuration = service->createCharacteristic(
      application_config::BLE_CONFIGURATION_CHARACTERISTIC_UUID,
      BLECharacteristic::PROPERTY_WRITE |
          BLECharacteristic::PROPERTY_WRITE_NR);
  BLECharacteristic *status = service->createCharacteristic(
      application_config::BLE_STATUS_CHARACTERISTIC_UUID,
      BLECharacteristic::PROPERTY_READ |
          BLECharacteristic::PROPERTY_NOTIFY);
#if defined(CONFIG_BLUEDROID_ENABLED)
#if defined(CONFIG_BLUEDROID_ENABLED)
  status->addDescriptor(new BLE2902());
#endif
#endif
  status->setValue("{\"type\":\"status\",\"status\":\"ready\"}");
  statusCharacteristic = status;
  configuration->setCallbacks(new BleConfigurationCallbacks());
  BLECharacteristic *events = service->createCharacteristic(
      application_config::BLE_CONTROL_CHARACTERISTIC_UUID,
      BLECharacteristic::PROPERTY_WRITE |
          BLECharacteristic::PROPERTY_WRITE_NR);
  events->setCallbacks(new BleControlCallbacks());
  service->start();
  BLEAdvertising *advertising = BLEDevice::getAdvertising();
  advertising->addServiceUUID(application_config::BLE_SERVICE_UUID);
  advertising->setScanResponse(true);
  BLEDevice::startAdvertising();
  Serial.printf(
      "BLE_READY name=%s service=%s id_char=%s config_char=%s control_char=%s "
      "status_char=%s device_id=%s\n",
      bleName.c_str(), application_config::BLE_SERVICE_UUID,
      application_config::BLE_DEVICE_ID_CHARACTERISTIC_UUID,
      application_config::BLE_CONFIGURATION_CHARACTERISTIC_UUID,
      application_config::BLE_CONTROL_CHARACTERISTIC_UUID,
      application_config::BLE_STATUS_CHARACTERISTIC_UUID, READER_DEVICE_ID);
}

void notifyBleStatus(const String &status) {
  if (statusCharacteristic == nullptr) {
    return;
  }
  const bool wifiStatus =
      status.startsWith("WIFI_") || status.startsWith("ERROR:CONFIG") ||
      status == "ERROR:STORAGE";
  const String type = wifiStatus ? "wifi_status" : "book_switch_status";
  DeviceState &state = deviceState();
  const String requestIdentifier =
      !state.activeBleRequestIdentifier.isEmpty()
          ? state.activeBleRequestIdentifier
          : (wifiStatus ? state.pendingNetworkRequestIdentifier
                        : state.pendingBookRequestIdentifier);
  String stateName;
  if (status == "WIFI_CONNECTED") {
    stateName = "connected";
  } else if (status == "WIFI_CONNECT_FAILED") {
    stateName = "failed";
  } else if (status == "WIFI_SAVED") {
    stateName = "saved";
  } else if (status == "BOOK_IDENTIFIED") {
    stateName = "book_identified";
  } else if (status == "BOOK_IDENTIFY_FAILED") {
    stateName = "failed";
  } else if (status == "BOOK_SWITCHING") {
    stateName = "switching";
  } else if (status.startsWith("ERROR:")) {
    stateName = "failed";
  } else {
    stateName = status;
    stateName.toLowerCase();
  }
  String payload = String("{\"type\":\"") + type + "\",\"requestId\":\"" +
                   requestIdentifier + "\",\"status\":\"" + stateName + "\"";
  if (!wifiStatus && !state.currentBookIdentifier.isEmpty()) {
    payload += String(",\"bookId\":\"") + state.currentBookIdentifier + "\"";
  }
  payload += "}";
  statusCharacteristic->setValue(payload.c_str());
  statusCharacteristic->notify();
}

void handleBleRequests() {
  DeviceState &state = deviceState();
  if (state.networkConfigurationPending) {
    state.networkConfigurationPending = false;
    const String networkName = state.pendingNetworkName;
    const String networkPassword = state.pendingNetworkPassword;
    state.activeBleRequestIdentifier =
        state.pendingNetworkRequestIdentifier;
    if (!saveNetworkCredentials(networkName, networkPassword)) {
      notifyBleStatus("ERROR:STORAGE");
      state.activeBleRequestIdentifier = "";
      return;
    }
    forgetWifiAssociation();
    notifyBleStatus("WIFI_SAVED");
    Serial.println("BLE_WIFI_CONFIG_SAVED");
    if (connectToWifi(30000)) {
      notifyBleStatus("WIFI_CONNECTED");
    } else {
      notifyBleStatus("WIFI_CONNECT_FAILED");
    }
    state.activeBleRequestIdentifier = "";
  }
  if (state.bookChangePending) {
    state.bookChangePending = false;
    state.activeBleRequestIdentifier = state.pendingBookRequestIdentifier;
    handleBookSwitch();
    state.activeBleRequestIdentifier = "";
  }
}
