#include "serial_console.h"

#include <Arduino.h>
#include <WiFi.h>
#include <esp_camera.h>

#include "camera_service.h"
#include "capture_service.h"
#include "device_state.h"
#include "network_diagnostics.h"
#include "reader_types.h"
#include "reading_state.h"
#include "stream_service.h"

namespace {

/**
 * @brief Returns the printable name of a reader state.
 *
 * @param state Reader state to format.
 * @return Constant state name.
 */
const char *readerStateName(ReaderState state) {
  switch (state) {
    case ReaderState::Searching:
      return "SEARCHING";
    case ReaderState::Settling:
      return "SETTLING";
    case ReaderState::Stable:
      return "STABLE";
    case ReaderState::Moving:
      return "MOVING";
  }
  return "UNKNOWN";
}

/** @brief Captures one SVGA frame and streams it over the serial port. */
void snapshotOverSerial() {
  DeviceState &state = deviceState();
  state.readingPaused = true;
  state.streamMode = false;
  if (switchToPageCaptureResolution()) {
    camera_fb_t *frameBuffer = esp_camera_fb_get();
    if (frameBuffer != nullptr) {
      Serial.printf("SNAPSHOT_BEGIN %u\n",
                    static_cast<unsigned>(frameBuffer->len));
      Serial.write(frameBuffer->buf, frameBuffer->len);
      Serial.println("\nSNAPSHOT_END");
      Serial.flush();
      esp_camera_fb_return(frameBuffer);
    } else {
      Serial.println("SNAPSHOT_FAIL");
    }
  }
  switchToMonitorResolution();
}

/** @brief Captures a page event triggered from the serial console. */
void captureManualPage() {
  MonitorFeatures current;
  if (captureMonitorFeatures(current)) {
    Serial.printf(
        "MANUAL_PAGE_BOX x0=%d y0=%d x1=%d y1=%d confidence=%.2f "
        "spine_valid=%s slope=%.3f intercept=%.1f spine_confidence=%.2f\n",
        current.pageBox.left, current.pageBox.top, current.pageBox.right,
        current.pageBox.bottom, current.pageBox.confidence,
        current.pageBox.spineValid ? "yes" : "no", current.pageBox.spineSlope,
        current.pageBox.spineIntercept, current.pageBox.spineConfidence);
    capturePageEvent(0.0f, current.pageBox, true);
  } else {
    Serial.println("MANUAL_PAGE_NOT_FOUND using=raw");
    const PageBox fullFrame;
    capturePageEvent(0.0f, fullFrame, true);
  }
}

/** @brief Prints the current device and detector status. */
void printStatus() {
  const DeviceState &state = deviceState();
  Serial.printf(
      "STATUS camera=%s psram=%s free_psram=%u state=%s wifi=%d baseline=%s "
      "events=%u\n",
      state.cameraReady ? "yes" : "no", psramFound() ? "yes" : "no",
      static_cast<unsigned>(ESP.getFreePsram()),
      readerStateName(readingState().readerState),
      static_cast<int>(WiFi.status()),
      readingState().hasAcceptedPage ? "yes" : "no",
      static_cast<unsigned>(state.eventCounter));
}

}  // namespace

void processSerialCommand() {
  if (!Serial.available()) {
    return;
  }
  String command = Serial.readStringUntil('\n');
  command.trim();
  command.toUpperCase();
  DeviceState &state = deviceState();
  if (command == "SNAPSHOT") {
    // Inspect the same sensor orientation and resolution as automatic uploads
    // without submitting a page-turn event to the server.
    snapshotOverSerial();
  } else if (command == "CAPTURE") {
    captureManualPage();
  } else if (command == "CAPTURE_RAW") {
    const PageBox fullFrame;
    capturePageEvent(0.0f, fullFrame, true);
  } else if (command == "STREAM_ON") {
    startStreaming();
  } else if (command == "READING_PAUSE") {
    state.readingPaused = true;
    state.streamMode = false;
    Serial.println("READING_PAUSED");
  } else if (command == "READING_START") {
    state.streamMode = false;
    if (state.currentBookIdentifier.isEmpty()) {
      Serial.println("READING_START_BLOCKED reason=no_book_id");
    } else {
      switchToMonitorResolution();
      resetReadingBaseline();
      state.readingPaused = false;
      Serial.println("READING_STARTED FIRST_PAGE_PENDING");
    }
  } else if (command == "STREAM_OFF") {
    stopStreaming();
  } else if (command == "HTTP_TEST" || command == "PING_EXAMPLE") {
    runHttpTest();
  } else if (command == "INFO" || command == "STATUS") {
    printStatus();
  } else if (command == "RESET" || command == "RESET_BASELINE") {
    resetReadingBaseline();
  } else if (command == "BOOK_CHANGED" || command == "CHANGE_BOOK") {
    state.bookChangePending = true;
  } else if (command.length() > 0) {
    Serial.printf("UNKNOWN_COMMAND %s\n", command.c_str());
  }
}
