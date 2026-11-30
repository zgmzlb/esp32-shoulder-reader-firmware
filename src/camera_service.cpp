#include "camera_service.h"

#include <Arduino.h>
#include <esp_camera.h>
#include <img_converters.h>

#include "application_config.h"
#include "gray_image.h"
#include "page_box_detector.h"
#include "psram_memory.h"

namespace {

/** @brief Camera power-down pin; -1 when the board ties it permanently on. */
constexpr int CAMERA_POWER_DOWN_PIN = -1;

/** @brief Camera reset pin; -1 when the board ties it permanently released. */
constexpr int CAMERA_RESET_PIN = -1;

/** @brief Camera master clock pin. */
constexpr int CAMERA_EXTERNAL_CLOCK_PIN = 15;

/** @brief Camera SCCB data pin. */
constexpr int CAMERA_SCCB_DATA_PIN = 4;

/** @brief Camera SCCB clock pin. */
constexpr int CAMERA_SCCB_CLOCK_PIN = 5;

/** @brief Camera data bit 0 pin. */
constexpr int CAMERA_DATA_0_PIN = 11;

/** @brief Camera data bit 1 pin. */
constexpr int CAMERA_DATA_1_PIN = 9;

/** @brief Camera data bit 2 pin. */
constexpr int CAMERA_DATA_2_PIN = 8;

/** @brief Camera data bit 3 pin. */
constexpr int CAMERA_DATA_3_PIN = 10;

/** @brief Camera data bit 4 pin. */
constexpr int CAMERA_DATA_4_PIN = 12;

/** @brief Camera data bit 5 pin. */
constexpr int CAMERA_DATA_5_PIN = 18;

/** @brief Camera data bit 6 pin. */
constexpr int CAMERA_DATA_6_PIN = 17;

/** @brief Camera data bit 7 pin. */
constexpr int CAMERA_DATA_7_PIN = 16;

/** @brief Camera vertical sync pin. */
constexpr int CAMERA_VERTICAL_SYNC_PIN = 6;

/** @brief Camera horizontal reference pin. */
constexpr int CAMERA_HORIZONTAL_REFERENCE_PIN = 7;

/** @brief Camera pixel clock pin. */
constexpr int CAMERA_PIXEL_CLOCK_PIN = 13;

/** @brief Sensor master clock frequency in hertz. */
constexpr int CAMERA_EXTERNAL_CLOCK_HZ = 20000000;

/** @brief Delay after a resolution change to let automatic exposure restart. */
constexpr uint32_t RESOLUTION_SETTLE_MILLISECONDS = 180;

/** @brief Delay between discarded frames after a resolution change. */
constexpr uint32_t FRAME_FLUSH_MILLISECONDS = 70;

/** @brief Number of discarded frames after a resolution change. */
constexpr int DISCARDED_FRAME_COUNT = 3;

/** @brief JPEG quality used by the monitor stream. */
constexpr int MONITOR_JPEG_QUALITY = 16;

/** @brief JPEG quality used for automatic page captures. */
constexpr int PAGE_CAPTURE_JPEG_QUALITY = 10;

/** @brief JPEG quality used for diagnostic preview frames. */
constexpr int STREAM_JPEG_QUALITY = 24;

/**
 * @brief Applies a sensor resolution and quality, then flushes stale frames.
 *
 * @param frameSize Requested sensor frame size.
 * @param jpegQuality Requested JPEG quality, where lower means higher quality.
 * @return True when the sensor accepted the change.
 */
bool configureFrameSize(framesize_t frameSize, int jpegQuality) {
  sensor_t *sensor = esp_camera_sensor_get();
  if (sensor == nullptr) {
    return false;
  }
  if (sensor->set_framesize(sensor, frameSize) != 0) {
    return false;
  }
  sensor->set_quality(sensor, jpegQuality);
  delay(RESOLUTION_SETTLE_MILLISECONDS);
  // Give automatic exposure several complete frames to settle after a large
  // resolution change. A single discarded frame stayed underexposed in the
  // shoulder-mounted indoor test.
  for (int index = 0; index < DISCARDED_FRAME_COUNT; ++index) {
    camera_fb_t *staleFrame = esp_camera_fb_get();
    if (staleFrame != nullptr) {
      esp_camera_fb_return(staleFrame);
    }
    delay(FRAME_FLUSH_MILLISECONDS);
  }
  return true;
}

}  // namespace

bool initializeCamera() {
  camera_config_t configuration = {};
  configuration.ledc_channel = LEDC_CHANNEL_0;
  configuration.ledc_timer = LEDC_TIMER_0;
  configuration.pin_d0 = CAMERA_DATA_0_PIN;
  configuration.pin_d1 = CAMERA_DATA_1_PIN;
  configuration.pin_d2 = CAMERA_DATA_2_PIN;
  configuration.pin_d3 = CAMERA_DATA_3_PIN;
  configuration.pin_d4 = CAMERA_DATA_4_PIN;
  configuration.pin_d5 = CAMERA_DATA_5_PIN;
  configuration.pin_d6 = CAMERA_DATA_6_PIN;
  configuration.pin_d7 = CAMERA_DATA_7_PIN;
  configuration.pin_xclk = CAMERA_EXTERNAL_CLOCK_PIN;
  configuration.pin_pclk = CAMERA_PIXEL_CLOCK_PIN;
  configuration.pin_vsync = CAMERA_VERTICAL_SYNC_PIN;
  configuration.pin_href = CAMERA_HORIZONTAL_REFERENCE_PIN;
  configuration.pin_sccb_sda = CAMERA_SCCB_DATA_PIN;
  configuration.pin_sccb_scl = CAMERA_SCCB_CLOCK_PIN;
  configuration.pin_pwdn = CAMERA_POWER_DOWN_PIN;
  configuration.pin_reset = CAMERA_RESET_PIN;
  configuration.xclk_freq_hz = CAMERA_EXTERNAL_CLOCK_HZ;
  configuration.pixel_format = PIXFORMAT_JPEG;
  // Allocate the frame buffer for the largest event frame. The sensor is
  // switched to QVGA immediately after init for the low-cost monitor loop.
  configuration.frame_size = FRAMESIZE_UXGA;
  configuration.jpeg_quality = PAGE_CAPTURE_JPEG_QUALITY;
  configuration.fb_count = 1;
  configuration.fb_location =
      psramFound() ? CAMERA_FB_IN_PSRAM : CAMERA_FB_IN_DRAM;
  configuration.grab_mode = CAMERA_GRAB_WHEN_EMPTY;
  const esp_err_t error = esp_camera_init(&configuration);
  if (error != ESP_OK) {
    Serial.printf("CAMERA_INIT_FAIL 0x%x\n", static_cast<unsigned>(error));
    return false;
  }
  sensor_t *sensor = esp_camera_sensor_get();
  if (sensor != nullptr) {
    Serial.printf("CAMERA_SENSOR pid=0x%02x ver=0x%02x mid=0x%02x%02x\n",
                  sensor->id.PID, sensor->id.VER, sensor->id.MIDH,
                  sensor->id.MIDL);
  }
  if (sensor == nullptr || sensor->set_framesize(sensor, FRAMESIZE_QVGA) != 0) {
    Serial.println("CAMERA_QVGA_SWITCH_FAIL");
    return false;
  }
  sensor->set_quality(sensor, MONITOR_JPEG_QUALITY);
  sensor->set_gain_ctrl(sensor, 1);
  sensor->set_exposure_ctrl(sensor, 1);
  sensor->set_aec2(sensor, 1);
  sensor->set_ae_level(sensor, 2);
  sensor->set_gainceiling(sensor, GAINCEILING_32X);
  // The shoulder mount presents the sensor upside down. Apply a 180-degree
  // rotation in the sensor so OCR and narration see the page upright.
  sensor->set_hmirror(sensor, 0);
  sensor->set_vflip(sensor, 1);
  sensor->set_brightness(sensor, 1);
  sensor->set_contrast(sensor, 2);
  sensor->set_sharpness(sensor, 2);
  delay(RESOLUTION_SETTLE_MILLISECONDS);
  for (int index = 0; index < DISCARDED_FRAME_COUNT; ++index) {
    camera_fb_t *staleFrame = esp_camera_fb_get();
    if (staleFrame != nullptr) {
      esp_camera_fb_return(staleFrame);
    }
    delay(FRAME_FLUSH_MILLISECONDS);
  }
  return true;
}

bool captureMonitorFeatures(MonitorFeatures &features) {
  camera_fb_t *frameBuffer = esp_camera_fb_get();
  if (frameBuffer == nullptr) {
    Serial.println("MONITOR_FRAME_FAIL");
    return false;
  }
  const size_t colorBufferBytes =
      frameBuffer->width * frameBuffer->height * 3;
  uint8_t *colorBuffer =
      static_cast<uint8_t *>(allocatePsram(colorBufferBytes));
  if (colorBuffer == nullptr) {
    Serial.printf("MONITOR_ALLOC_FAIL bytes=%u\n",
                  static_cast<unsigned>(colorBufferBytes));
    esp_camera_fb_return(frameBuffer);
    return false;
  }
  const bool decoded = fmt2rgb888(frameBuffer->buf, frameBuffer->len,
                                  frameBuffer->format, colorBuffer);
  const int width = static_cast<int>(frameBuffer->width);
  const int height = static_cast<int>(frameBuffer->height);
  esp_camera_fb_return(frameBuffer);
  if (!decoded) {
    Serial.println("MONITOR_DECODE_FAIL");
    free(colorBuffer);
    return false;
  }

  features.pageBox = detectPageBox(colorBuffer, width, height);
  if (features.pageBox.valid) {
    buildNormalizedGrid<application_config::MOTION_GRID_WIDTH,
                        application_config::MOTION_GRID_HEIGHT>(
        colorBuffer, width, height, features.pageBox, features.motion);
    buildNormalizedGrid<application_config::PAGE_GRID_WIDTH,
                        application_config::PAGE_GRID_HEIGHT>(
        colorBuffer, width, height, features.pageBox, features.page);
    // A second signature uses fixed sensor coordinates. Changes to the bright
    // page bounding box alone must not count as new page content.
    PageBox fullFrame;
    fullFrame.right = width - 1;
    fullFrame.bottom = height - 1;
    buildNormalizedGrid<application_config::PAGE_GRID_WIDTH,
                        application_config::PAGE_GRID_HEIGHT>(
        colorBuffer, width, height, fullFrame, features.scene);
  }
  free(colorBuffer);
  return features.pageBox.valid;
}

bool switchToMonitorResolution() {
  return configureFrameSize(FRAMESIZE_QVGA, MONITOR_JPEG_QUALITY);
}

bool switchToPageCaptureResolution() {
  return configureFrameSize(FRAMESIZE_SVGA, PAGE_CAPTURE_JPEG_QUALITY);
}

bool switchToManualCaptureResolution() {
  return configureFrameSize(FRAMESIZE_UXGA, PAGE_CAPTURE_JPEG_QUALITY);
}

bool switchToStreamResolution() {
  return configureFrameSize(FRAMESIZE_QVGA, STREAM_JPEG_QUALITY);
}
