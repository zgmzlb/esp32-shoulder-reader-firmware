#include "capture_service.h"

#include <time.h>

#include <Arduino.h>
#include <esp_camera.h>
#include <img_converters.h>

#include "application_config.h"
#include "camera_service.h"
#include "device_api_client.h"
#include "device_config.h"
#include "device_state.h"
#include "image_warping.h"
#include "psram_memory.h"
#include "reading_state.h"

namespace {

/** @brief Delay multiplier applied between page upload attempts. */
constexpr uint32_t UPLOAD_RETRY_DELAY_MILLISECONDS = 1000;

/** @brief Uptime in milliseconds when the previous page event was logged. */
uint32_t previousPageEventMilliseconds = 0;

/**
 * @brief Builds the metadata used by the serial fallback transport.
 *
 * @param identifier Page event identifier.
 * @param width Image width in pixels.
 * @param height Image height in pixels.
 * @param pageDistance Signature distance that triggered the event.
 * @param monitorPageBox Page box from the monitor frame.
 * @param cropped Whether the uploaded image was cropped on the device.
 * @return Metadata JSON string.
 */
String buildEventMetadata(uint32_t identifier, uint32_t width, uint32_t height,
                          float pageDistance, const PageBox &monitorPageBox,
                          bool cropped) {
  String json;
  json.reserve(320);
  json += "{\"device_id\":\"" READER_DEVICE_ID "\",\"event_id\":";
  json += identifier;
  json += ",\"captured_at_ms\":";
  json += millis();
  json += ",\"image_width\":";
  json += width;
  json += ",\"image_height\":";
  json += height;
  json += ",\"vector_distance\":";
  json += String(pageDistance, 4);
  json += ",\"cropped\":";
  json += cropped ? "true" : "false";
  json += ",\"monitor_box\":[";
  json += monitorPageBox.left;
  json += ',';
  json += monitorPageBox.top;
  json += ',';
  json += monitorPageBox.right;
  json += ',';
  json += monitorPageBox.bottom;
  json += "],\"spine\":[";
  json += String(monitorPageBox.spineSlope, 4);
  json += ',';
  json += String(monitorPageBox.spineIntercept, 2);
  json += ',';
  json += monitorPageBox.spineValid ? "true" : "false";
  json += "]}";
  return json;
}

/**
 * @brief Writes an event to the serial transport when it is compiled in.
 *
 * @param jpegData JPEG bytes to write.
 * @param jpegLength JPEG byte count.
 * @param metadata Metadata JSON string.
 */
void sendSerialFallback(const uint8_t *jpegData, size_t jpegLength,
                        const String &metadata) {
#if READER_SERIAL_FALLBACK
  Serial.printf("EVENT_BEGIN %u %u\n",
                static_cast<unsigned>(metadata.length()),
                static_cast<unsigned>(jpegLength));
  Serial.write(reinterpret_cast<const uint8_t *>(metadata.c_str()),
               metadata.length());
  Serial.write(jpegData, jpegLength);
  Serial.write('\n');
  Serial.println("EVENT_END");
  Serial.flush();
#else
  (void)jpegData;
  (void)jpegLength;
  (void)metadata;
#endif
}

/**
 * @brief Builds an event identifier that is stable across upload retries.
 *
 * @param identifier Page event identifier.
 * @return Client event identifier string.
 */
String buildClientEventIdentifier(uint32_t identifier) {
  return String(READER_DEVICE_ID "-page-") +
         String(static_cast<unsigned long>(time(nullptr))) + "-" +
         String(millis()) + "-" + String(identifier);
}

}  // namespace

bool capturePageEvent(float pageDistance, const PageBox &monitorPageBox,
                      bool manual, bool initial) {
  const uint32_t captureStartedMilliseconds = millis();
  // Automatic narration is uploaded at 800x600. Capture at that resolution
  // directly to avoid decoding a larger frame only to resize it down again.
  const bool resolutionReady =
      manual ? switchToManualCaptureResolution()
             : switchToPageCaptureResolution();
  if (!resolutionReady) {
    Serial.println("UXGA_SWITCH_FAIL");
    return false;
  }
  camera_fb_t *frameBuffer = esp_camera_fb_get();
  if (frameBuffer == nullptr) {
    Serial.println("UXGA_FRAME_FAIL");
    switchToMonitorResolution();
    return false;
  }

  uint8_t *eventJpeg = frameBuffer->buf;
  size_t eventLength = frameBuffer->len;
  uint32_t outputWidth = frameBuffer->width;
  uint32_t outputHeight = frameBuffer->height;
  bool ownsJpeg = false;
  bool cropped = false;

  const size_t colorBufferBytes =
      frameBuffer->width * frameBuffer->height * 3;
  // Manual captures are always sent as the untouched sensor JPEG. This keeps
  // the diagnostic path independent of page detection and warping.
  uint8_t *colorBuffer =
      application_config::LOCAL_PAGE_CROP && !manual && monitorPageBox.valid
          ? static_cast<uint8_t *>(allocatePsram(colorBufferBytes))
          : nullptr;
  if (colorBuffer != nullptr &&
      fmt2rgb888(frameBuffer->buf, frameBuffer->len, frameBuffer->format,
                 colorBuffer)) {
    int left = monitorPageBox.valid
                   ? monitorPageBox.left *
                         static_cast<int>(frameBuffer->width) / 320
                   : 0;
    int top = monitorPageBox.valid
                  ? monitorPageBox.top *
                        static_cast<int>(frameBuffer->height) / 240
                  : 0;
    int right = monitorPageBox.valid
                    ? (monitorPageBox.right + 1) *
                          static_cast<int>(frameBuffer->width) / 320
                    : static_cast<int>(frameBuffer->width);
    int bottom = monitorPageBox.valid
                     ? (monitorPageBox.bottom + 1) *
                           static_cast<int>(frameBuffer->height) / 240
                     : static_cast<int>(frameBuffer->height);
    left = constrain(left, 0, static_cast<int>(frameBuffer->width) - 2);
    top = constrain(top, 0, static_cast<int>(frameBuffer->height) - 2);
    right = constrain(right, left + 2, static_cast<int>(frameBuffer->width));
    bottom = constrain(bottom, top + 2, static_cast<int>(frameBuffer->height));
    uint8_t *flattenedColor = static_cast<uint8_t *>(allocatePsram(
        static_cast<size_t>(application_config::FLATTENED_IMAGE_WIDTH) *
        application_config::FLATTENED_IMAGE_HEIGHT * 3));
    QuadPoint topLeftPoint;
    topLeftPoint.horizontal = static_cast<float>(left);
    topLeftPoint.vertical = static_cast<float>(top);
    QuadPoint topRightPoint;
    topRightPoint.horizontal = static_cast<float>(right - 1);
    topRightPoint.vertical = static_cast<float>(top);
    QuadPoint bottomRightPoint;
    bottomRightPoint.horizontal = static_cast<float>(right - 1);
    bottomRightPoint.vertical = static_cast<float>(bottom - 1);
    QuadPoint bottomLeftPoint;
    bottomLeftPoint.horizontal = static_cast<float>(left);
    bottomLeftPoint.vertical = static_cast<float>(bottom - 1);
    const bool warped =
        flattenedColor != nullptr &&
        warpQuadColor(colorBuffer, frameBuffer->width, frameBuffer->height,
                      topLeftPoint, topRightPoint, bottomRightPoint,
                      bottomLeftPoint, flattenedColor,
                      application_config::FLATTENED_IMAGE_WIDTH,
                      application_config::FLATTENED_IMAGE_HEIGHT);
    uint8_t *croppedJpeg = nullptr;
    size_t croppedLength = 0;
    const bool encoded =
        warped &&
        fmt2jpg(flattenedColor,
                static_cast<size_t>(application_config::FLATTENED_IMAGE_WIDTH) *
                    application_config::FLATTENED_IMAGE_HEIGHT * 3,
                application_config::FLATTENED_IMAGE_WIDTH,
                application_config::FLATTENED_IMAGE_HEIGHT, PIXFORMAT_RGB888,
                application_config::FLATTENED_JPEG_QUALITY, &croppedJpeg,
                &croppedLength);
    const bool completeJpeg = encoded && croppedJpeg != nullptr &&
                              croppedLength >= 4 && croppedJpeg[0] == 0xff &&
                              croppedJpeg[1] == 0xd8 &&
                              croppedJpeg[croppedLength - 2] == 0xff &&
                              croppedJpeg[croppedLength - 1] == 0xd9;
    if (completeJpeg) {
      eventJpeg = croppedJpeg;
      eventLength = croppedLength;
      outputWidth = application_config::FLATTENED_IMAGE_WIDTH;
      outputHeight = application_config::FLATTENED_IMAGE_HEIGHT;
      ownsJpeg = true;
      cropped = true;
    } else {
      Serial.printf("FLAT_JPEG_FAIL encoded=%s warped=%s bytes=%u fallback=uxga\n",
                    encoded ? "yes" : "no", warped ? "yes" : "no",
                    static_cast<unsigned>(croppedLength));
      if (croppedJpeg != nullptr) {
        free(croppedJpeg);
      }
    }
    if (flattenedColor != nullptr) {
      free(flattenedColor);
    }
  }
  if (colorBuffer != nullptr) {
    free(colorBuffer);
  }

  const uint32_t identifier = ++deviceState().eventCounter;
  Serial.printf("CAPTURE_READY processing_ms=%u source=%ux%u\n",
                static_cast<unsigned>(millis() - captureStartedMilliseconds),
                frameBuffer->width, frameBuffer->height);
  const String metadata =
      buildEventMetadata(identifier, outputWidth, outputHeight, pageDistance,
                         monitorPageBox, cropped);
  // Manual CAPTURE commands use the same upload path as automatic page turns;
  // this makes a serial-triggered image a real server upload as well.
  bool uploaded = false;
  for (uint8_t attempt = 0;
       attempt < application_config::PAGE_UPLOAD_ATTEMPT_COUNT && !uploaded;
       ++attempt) {
    if (attempt > 0) {
      delay(static_cast<uint32_t>(attempt) *
            UPLOAD_RETRY_DELAY_MILLISECONDS);
    }
    uploaded = uploadPageTurningEvent(
        eventJpeg, eventLength, deviceState().currentBookIdentifier);
    Serial.printf("PAGE_UPLOAD_ATTEMPT id=%u attempt=%u result=%s\n",
                  static_cast<unsigned>(identifier),
                  static_cast<unsigned>(attempt + 1),
                  uploaded ? "ok" : "failed");
  }
  if (!uploaded) {
    sendSerialFallback(eventJpeg, eventLength, metadata);
  }
  const uint32_t eventGapMilliseconds = previousPageEventMilliseconds
                                            ? millis() - previousPageEventMilliseconds
                                            : 0;
  previousPageEventMilliseconds = millis();
  Serial.printf(
      "PAGE_EVENT id=%u reason=%s gap_ms=%u distance=%.3f jpeg=%u size=%ux%u "
      "cropped=%s\n",
      static_cast<unsigned>(identifier),
      manual ? "manual" : (initial ? "initial" : "turn"),
      static_cast<unsigned>(eventGapMilliseconds), pageDistance,
      static_cast<unsigned>(eventLength), static_cast<unsigned>(outputWidth),
      static_cast<unsigned>(outputHeight), cropped ? "yes" : "no");

  if (ownsJpeg) {
    free(eventJpeg);
  }
  esp_camera_fb_return(frameBuffer);
  const bool restored = switchToMonitorResolution();
  if (!restored) {
    Serial.println("QVGA_RESTORE_FAIL");
  }
  markCaptureCompleted(restored);
  return restored;
}
