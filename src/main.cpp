#include <time.h>

#include <Arduino.h>
#include <WiFi.h>

#include "application_config.h"
#include "ble_service.h"
#include "camera_service.h"
#include "device_state.h"
#include "heartbeat_service.h"
#include "page_detection_service.h"
#include "serial_console.h"
#include "settings_store.h"
#include "stream_service.h"
#include "wifi_service.h"

namespace {

/** @brief Uptime in milliseconds when the previous monitor frame was handled. */
uint32_t lastMonitorMilliseconds = 0;

}  // namespace

void setup() {
  Serial.begin(115200);
  Serial.setTimeout(80);
  delay(1200);
  Serial.println("SHOULDER_READER_START");

  loadStoredSettings();
  DeviceState &state = deviceState();
  state.readingPaused = state.currentBookIdentifier.isEmpty();

  beginWifiManagement();
  state.cameraReady = initializeCamera();
  Serial.printf("CAMERA_INIT_%s psram=%s free_psram=%u\n",
                state.cameraReady ? "OK" : "FAIL",
                psramFound() ? "yes" : "no",
                static_cast<unsigned>(ESP.getFreePsram()));

  // Start the BLE controller before Wi-Fi. On this ESP32-S3 Arduino BLE stack,
  // enabling the controller after Wi-Fi startup can abort in coex_enable().
  startBleIdentity();
  if (!state.configuredNetworkName.isEmpty()) {
    connectToWifi();
  }
  configTime(0, 0, "pool.ntp.org", "time.nist.gov");
  startHeartbeatTask();
  Serial.println(
      "COMMANDS CAPTURE CAPTURE_RAW STREAM_ON STREAM_OFF HTTP_TEST INFO "
      "RESET_BASELINE");
}

void loop() {
  processSerialCommand();
  handleBleRequests();

  DeviceState &state = deviceState();
  if (state.streamMode) {
    processStreaming();
    delay(2);
    return;
  }
  if (!state.readingPaused && state.cameraReady &&
      millis() - lastMonitorMilliseconds >=
          application_config::MONITOR_INTERVAL_MILLISECONDS) {
    lastMonitorMilliseconds = millis();
    processMonitorFrame();
  }
  delay(5);
}
