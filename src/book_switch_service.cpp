#include "book_switch_service.h"

#include <Arduino.h>
#include <esp_camera.h>

#include "ble_service.h"
#include "camera_service.h"
#include "device_api_client.h"
#include "device_state.h"
#include "reading_state.h"
#include "settings_store.h"
#include "wifi_service.h"

namespace {

/** @brief Timeout used when reconnecting Wi-Fi for a book swap. */
constexpr uint32_t BOOK_SWITCH_WIFI_TIMEOUT_MILLISECONDS = 30000;

}  // namespace

void handleBookSwitch() {
  DeviceState &state = deviceState();
  const String previousBookIdentifier = state.currentBookIdentifier;
  state.readingPaused = true;
  state.streamMode = false;
  notifyBleStatus("BOOK_SWITCHING");
  Serial.println("BOOK_SWITCH_BEGIN capture=cover");
  if (!connectToWifi(BOOK_SWITCH_WIFI_TIMEOUT_MILLISECONDS)) {
    Serial.println("BOOK_SWITCH_WIFI_UNAVAILABLE");
  }

  bool identified = false;
  String newBookIdentifier;
  if (state.cameraReady && switchToPageCaptureResolution()) {
    camera_fb_t *coverFrame = esp_camera_fb_get();
    if (coverFrame != nullptr) {
      identified = identifyBookCover(coverFrame->buf, coverFrame->len,
                                     newBookIdentifier);
      esp_camera_fb_return(coverFrame);
    } else {
      Serial.println("BOOK_COVER_CAPTURE_FAIL");
    }
    switchToMonitorResolution();
  }

  if (identified) {
    state.currentBookIdentifier = newBookIdentifier;
    saveBookIdentifier(newBookIdentifier);
    state.eventCounter = 0;
    resetReadingBaseline();
    state.readingPaused = false;
    notifyBleStatus("BOOK_IDENTIFIED");
    Serial.println("BOOK_SWITCH_DONE baseline_reset=yes");
  } else {
    state.currentBookIdentifier = previousBookIdentifier;
    state.readingPaused = true;
    notifyBleStatus("BOOK_IDENTIFY_FAILED");
    Serial.println("BOOK_SWITCH_FAIL reading_paused=yes retry_switch_book");
  }
}
