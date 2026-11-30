#pragma once

#include <stddef.h>
#include <stdint.h>

/**
 * @file application_config.h
 * @brief Compile-time tuning values shared by the reader firmware modules.
 *
 * Every value is a constant expression so the compiler can fold it into the
 * detection and networking loops. Hardware pin mapping lives in
 * camera_service.cpp because it only describes the OV2640 wiring of this board.
 */
namespace application_config {

/** @brief Interval between two monitor frames; zero processes frames back to back. */
constexpr uint32_t MONITOR_INTERVAL_MILLISECONDS = 0;

/** @brief Interval between two detection diagnostic log lines. */
constexpr uint32_t DETECTION_LOG_INTERVAL_MILLISECONDS = 2000;

/** @brief Consecutive stable frames required before content is compared. */
constexpr uint8_t STABLE_FRAMES_REQUIRED = 2;

/** @brief Motion score at or above which the reader enters the moving state. */
constexpr float MOTION_THRESHOLD = 0.12f;

/** @brief Motion score above which the reader is still considered settling. */
constexpr float STABLE_THRESHOLD = 0.12f;

/** @brief Page signature distance that is large enough to be a new page. */
constexpr float PAGE_CHANGE_THRESHOLD = 0.30f;

/** @brief Scene signature distance that must also change for a new page. */
constexpr float SCENE_CHANGE_THRESHOLD = 0.22f;

/** @brief Maximum page distance still treated as the same accepted content. */
constexpr float REFRESH_PAGE_DISTANCE = 0.20f;

/** @brief Maximum scene distance still treated as the same accepted content. */
constexpr float REFRESH_SCENE_DISTANCE = 0.16f;

/** @brief Maximum anchor distance still treated as unchanged content. */
constexpr float ANCHOR_SCENE_DISTANCE = 0.22f;

/** @brief Distance below which a frame matches the stored candidate page. */
constexpr float CANDIDATE_MATCH_DISTANCE = 0.16f;

/** @brief Page distance below which the reader is considered idle. */
constexpr float IDLE_PAGE_DISTANCE = 0.15f;

/** @brief Scene distance below which the reader is considered idle. */
constexpr float IDLE_SCENE_DISTANCE = 0.15f;

/** @brief Translation tolerance used when comparing page signatures. */
constexpr int PAGE_SIGNATURE_MAXIMUM_SHIFT = 2;

/** @brief Translation tolerance used when comparing candidate signatures. */
constexpr int CANDIDATE_SIGNATURE_MAXIMUM_SHIFT = 1;

/** @brief Translation tolerance used when comparing consecutive motion grids. */
constexpr int MOTION_SIGNATURE_MAXIMUM_SHIFT = 1;

/** @brief Motion grid width in cells. */
constexpr int MOTION_GRID_WIDTH = 32;

/** @brief Motion grid height in cells. */
constexpr int MOTION_GRID_HEIGHT = 24;

/** @brief Total number of motion grid cells. */
constexpr int MOTION_GRID_CELL_COUNT = MOTION_GRID_WIDTH * MOTION_GRID_HEIGHT;

/** @brief Page signature grid width in cells. */
constexpr int PAGE_GRID_WIDTH = 16;

/** @brief Page signature grid height in cells. */
constexpr int PAGE_GRID_HEIGHT = 16;

/** @brief Total number of page signature cells. */
constexpr int PAGE_GRID_CELL_COUNT = PAGE_GRID_WIDTH * PAGE_GRID_HEIGHT;

/** @brief Output width used when local page flattening is enabled. */
constexpr int FLATTENED_IMAGE_WIDTH = 800;

/** @brief Output height used when local page flattening is enabled. */
constexpr int FLATTENED_IMAGE_HEIGHT = 600;

/** @brief JPEG quality used for locally flattened event images. */
constexpr int FLATTENED_JPEG_QUALITY = 78;

/**
 * @brief Whether to crop and flatten event images on the device.
 *
 * The current axis-aligned crop is not true perspective flattening, so the
 * sensor JPEG is uploaded and the server performs flattening instead.
 */
constexpr bool LOCAL_PAGE_CROP = false;

/** @brief Minimum delay between two confirmed page-turn events. */
constexpr uint32_t EVENT_COOLDOWN_MILLISECONDS = 700;

/** @brief Settle time after a capture before the monitor baseline is relearned. */
constexpr uint32_t REBASE_SETTLE_MILLISECONDS = 800;

/** @brief Interval between two device heartbeat requests. */
constexpr uint32_t HEARTBEAT_INTERVAL_MILLISECONDS = 4000;

/** @brief Interval between two preview stream requests. */
constexpr uint32_t STREAM_INTERVAL_MILLISECONDS = 700;

/** @brief Default Wi-Fi association timeout in milliseconds. */
constexpr uint32_t WIFI_CONNECT_TIMEOUT_MILLISECONDS = 8000;

/** @brief Minimum interval before an association attempt is restarted. */
constexpr uint32_t WIFI_REASSOCIATION_INTERVAL_MILLISECONDS = 15000;

/** @brief TCP connection timeout in milliseconds. */
constexpr uint32_t NETWORK_CONNECT_TIMEOUT_MILLISECONDS = 8000;

/** @brief TLS handshake timeout in seconds. */
constexpr uint32_t NETWORK_HANDSHAKE_TIMEOUT_SECONDS = 10;

/** @brief Default HTTP response timeout in milliseconds. */
constexpr uint32_t NETWORK_RESPONSE_TIMEOUT_MILLISECONDS = 10000;

/** @brief HTTP response timeout for page uploads in milliseconds. */
constexpr uint32_t PAGE_UPLOAD_RESPONSE_TIMEOUT_MILLISECONDS = 15000;

/** @brief HTTP response timeout for preview frames in milliseconds. */
constexpr uint32_t PAGE_PREVIEW_RESPONSE_TIMEOUT_MILLISECONDS = 8000;

/** @brief Total time budget for one HTTP request body write. */
constexpr uint32_t NETWORK_SEND_TIMEOUT_MILLISECONDS = 20000;

/** @brief Maximum response body bytes kept in memory; extra bytes are drained. */
constexpr uint32_t MAXIMUM_RESPONSE_BODY_BYTES = 8192;

/** @brief Number of upload attempts for one confirmed page event. */
constexpr uint8_t PAGE_UPLOAD_ATTEMPT_COUNT = 3;

/** @brief Heartbeat FreeRTOS task stack size in bytes. */
constexpr uint32_t HEARTBEAT_TASK_STACK_SIZE = 8192;

/** @brief Heartbeat FreeRTOS task priority. */
constexpr uint32_t HEARTBEAT_TASK_PRIORITY = 2;

/** @brief CPU core that runs the heartbeat task. */
constexpr int HEARTBEAT_TASK_CORE = 0;

/** @brief HTTP user agent shared by every request. */
constexpr const char *READER_USER_AGENT =
    "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 "
    "(KHTML, like Gecko) Chrome/132.0.0.0 Safari/537.36";

/** @brief BLE service UUID exposed by the device. */
constexpr const char *BLE_SERVICE_UUID = "12345678-1234-5678-1234-56789abcdef0";

/** @brief BLE characteristic UUID that exposes the device identifier. */
constexpr const char *BLE_DEVICE_ID_CHARACTERISTIC_UUID =
    "12345678-1234-5678-1234-56789abcdef1";

/** @brief BLE characteristic UUID that accepts Wi-Fi configuration writes. */
constexpr const char *BLE_CONFIGURATION_CHARACTERISTIC_UUID =
    "12345678-1234-5678-1234-56789abcdef2";

/** @brief BLE characteristic UUID that accepts control writes. */
constexpr const char *BLE_CONTROL_CHARACTERISTIC_UUID =
    "12345678-1234-5678-1234-56789abcdef3";

/** @brief BLE characteristic UUID that publishes status notifications. */
constexpr const char *BLE_STATUS_CHARACTERISTIC_UUID =
    "12345678-1234-5678-1234-56789abcdef4";

/** @brief Advertised BLE name. */
constexpr const char *BLE_ADVERTISED_NAME = "PicBook";

/** @brief Maximum accepted BLE configuration payload size in bytes. */
constexpr size_t BLE_CONFIGURATION_MAXIMUM_BYTES = 512;

/** @brief Maximum number of fragments in a fragmented BLE configuration payload. */
constexpr int BLE_CONFIGURATION_MAXIMUM_FRAGMENTS = 16;

}  // namespace application_config
