#include "stream_service.h"

#include <Arduino.h>
#include <WiFi.h>
#include <esp_camera.h>

#include "application_config.h"
#include "camera_service.h"
#include "device_api_client.h"
#include "device_state.h"

namespace {

/** @brief Uptime in milliseconds when the previous preview request started. */
uint32_t lastStreamRequestMilliseconds = 0;

}  // namespace

bool startStreaming() {
  DeviceState &state = deviceState();
  if (state.streamMode) {
    return true;
  }
  if (!switchToStreamResolution()) {
    Serial.println("STREAM_START_FAIL");
    return false;
  }
  if (!prepareDeviceApiConnection()) {
    Serial.println("STREAM_TLS_CONNECT_FAIL");
    switchToMonitorResolution();
    return false;
  }
  lastStreamRequestMilliseconds = 0;
  state.streamMode = true;
  Serial.printf("STREAM_ON target_request_gap_ms=%u\n",
                static_cast<unsigned>(
                    application_config::STREAM_INTERVAL_MILLISECONDS));
  return true;
}

void stopStreaming() {
  deviceState().streamMode = false;
  lastStreamRequestMilliseconds = 0;
  switchToMonitorResolution();
  Serial.println("STREAM_OFF");
}

void processStreaming() {
  DeviceState &state = deviceState();
  if (!state.streamMode) {
    return;
  }
  const uint32_t nowMilliseconds = millis();
  if (lastStreamRequestMilliseconds != 0 &&
      nowMilliseconds - lastStreamRequestMilliseconds <
          application_config::STREAM_INTERVAL_MILLISECONDS) {
    return;
  }

  const uint32_t requestStartMilliseconds = millis();
  const uint32_t requestGapMilliseconds =
      lastStreamRequestMilliseconds == 0
          ? 0
          : requestStartMilliseconds - lastStreamRequestMilliseconds;
  lastStreamRequestMilliseconds = requestStartMilliseconds;

  camera_fb_t *frameBuffer = esp_camera_fb_get();
  if (frameBuffer == nullptr) {
    Serial.println("STREAM_CAPTURE_FAIL");
    return;
  }
  const uint32_t identifier = ++state.eventCounter;
  Serial.printf("STREAM_UPLOAD_BEGIN jpeg_bytes=%u rssi=%d\n",
                static_cast<unsigned>(frameBuffer->len), WiFi.RSSI());
  const bool sent =
      sendPagePreviewFrame(frameBuffer->buf, frameBuffer->len);
  Serial.printf("STREAM_REQUEST_GAP_MS %u\n",
                static_cast<unsigned>(requestGapMilliseconds));
  Serial.printf("STREAM_RESULT id=%u status=%s bytes=%u elapsed_ms=%u\n",
                static_cast<unsigned>(identifier),
                sent ? "sent" : "send_fail",
                static_cast<unsigned>(frameBuffer->len),
                static_cast<unsigned>(millis() - requestStartMilliseconds));
  esp_camera_fb_return(frameBuffer);
}
