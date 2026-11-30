#include "wifi_service.h"

#include <Arduino.h>
#include <WiFi.h>

#include "device_state.h"

namespace {

/** @brief Whether WiFi.begin() has already been issued for the current network. */
bool wifiBeginIssued = false;

/** @brief Uptime in milliseconds of the last WiFi.begin() call. */
uint32_t lastWifiBeginMilliseconds = 0;

/**
 * @brief Logs Wi-Fi stack events without blocking the networking services.
 *
 * @param event Event identifier raised by the Wi-Fi driver.
 * @param info Event payload raised by the Wi-Fi driver.
 */
void handleWifiEvent(WiFiEvent_t event, WiFiEventInfo_t info) {
  if (event == ARDUINO_EVENT_WIFI_STA_DISCONNECTED) {
    wifiBeginIssued = false;
    Serial.printf("WIFI_DISCONNECTED reason=%d\n",
                  info.wifi_sta_disconnected.reason);
  } else if (event == ARDUINO_EVENT_WIFI_STA_GOT_IP) {
    Serial.printf("WIFI_GOT_IP ip=%s rssi=%d\n",
                  WiFi.localIP().toString().c_str(), WiFi.RSSI());
  }
}

}  // namespace

void beginWifiManagement() {
  WiFi.persistent(false);
  // Keep modem sleep enabled: the ESP-IDF coexistence layer requires it when
  // Wi-Fi and BLE share the radio. Connection reuse removes the per-request
  // wake-up penalty instead of disabling sleep.
  WiFi.onEvent(handleWifiEvent);
}

bool connectToWifi(uint32_t timeoutMilliseconds) {
  const DeviceState &state = deviceState();
  if (state.configuredNetworkName.isEmpty()) {
    return false;
  }
  if (WiFi.status() == WL_CONNECTED) {
    return true;
  }
  if (WiFi.getMode() != WIFI_STA) {
    WiFi.mode(WIFI_STA);
  }
  WiFi.setAutoReconnect(true);
  // Do not restart association on every retry while the driver is already
  // trying to rejoin the access point.
  if (!wifiBeginIssued ||
      millis() - lastWifiBeginMilliseconds >=
          application_config::WIFI_REASSOCIATION_INTERVAL_MILLISECONDS) {
    WiFi.begin(state.configuredNetworkName.c_str(),
               state.configuredNetworkPassword.c_str());
    lastWifiBeginMilliseconds = millis();
    wifiBeginIssued = true;
    Serial.println("WIFI_CONNECTING");
  }
  const uint32_t startedAtMilliseconds = millis();
  while (WiFi.status() != WL_CONNECTED &&
         millis() - startedAtMilliseconds < timeoutMilliseconds) {
    delay(100);
  }
  const bool connected = WiFi.status() == WL_CONNECTED;
  if (connected) {
    wifiBeginIssued = false;
  }
  Serial.printf("WIFI_%s", connected ? "OK" : "FAIL");
  if (connected) {
    Serial.printf(" ip=%s", WiFi.localIP().toString().c_str());
  }
  Serial.println();
  return connected;
}

void forgetWifiAssociation() {
  wifiBeginIssued = false;
  WiFi.disconnect(false, false);
}
