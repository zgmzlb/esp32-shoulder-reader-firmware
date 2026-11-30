#pragma once

#include "reader_types.h"

/**
 * @file camera_service.h
 * @brief Camera initialization, resolution switching and monitor sampling.
 */

/**
 * @brief Initializes the OV2640 camera and leaves it at the monitor resolution.
 *
 * @return True when the camera initialized and accepted the monitor settings.
 */
bool initializeCamera();

/**
 * @brief Captures one monitor frame and extracts its compact signatures.
 *
 * @param features Output signatures and page box.
 * @return True when a valid page box was found.
 */
bool captureMonitorFeatures(MonitorFeatures &features);

/**
 * @brief Switches the sensor to the low-cost QVGA monitor mode.
 *
 * @return True when the sensor accepted the change.
 */
bool switchToMonitorResolution();

/**
 * @brief Switches the sensor to the SVGA resolution used for page events.
 *
 * @return True when the sensor accepted the change.
 */
bool switchToPageCaptureResolution();

/**
 * @brief Switches the sensor to the UXGA resolution used for manual captures.
 *
 * @return True when the sensor accepted the change.
 */
bool switchToManualCaptureResolution();

/**
 * @brief Switches the sensor to the lower-quality stream preview mode.
 *
 * @return True when the sensor accepted the change.
 */
bool switchToStreamResolution();
