#pragma once

#include <stdint.h>

#include "application_config.h"

/**
 * @file reader_types.h
 * @brief Value types shared by the camera, detection and capture modules.
 */

/**
 * @brief High level state of the page-turn detector.
 */
enum class ReaderState : uint8_t {
  /** No usable page is visible yet. */
  Searching,
  /** A page is visible but camera motion or content confirmation is pending. */
  Settling,
  /** The page has been stable long enough for content comparison. */
  Stable,
  /** Significant motion is currently visible. */
  Moving,
};

/**
 * @brief Bounding box of the detected page inside the monitor frame.
 *
 * Coordinates are expressed in monitor-frame pixels (QVGA, 320x240).
 */
struct PageBox {
  /** Left edge in pixels. */
  int left = 0;
  /** Top edge in pixels. */
  int top = 0;
  /** Right edge in pixels, inclusive. */
  int right = 0;
  /** Bottom edge in pixels, inclusive. */
  int bottom = 0;
  /** Confidence in the bounding box, from 0.0 to 1.0. */
  float confidence = 0.0f;
  /** Approximate book gutter slope in monitor coordinates. */
  float spineSlope = 0.0f;
  /** Approximate book gutter horizontal intercept in monitor coordinates. */
  float spineIntercept = 0.0f;
  /** Confidence in the gutter estimate, from 0.0 to 1.0. */
  float spineConfidence = 0.0f;
  /** Whether the gutter estimate is usable. */
  bool spineValid = false;
  /** Whether the bounding box is usable. */
  bool valid = false;
};

/**
 * @brief A point in source-image coordinates used for quad warping.
 */
struct QuadPoint {
  /** Horizontal coordinate. */
  float horizontal = 0.0f;
  /** Vertical coordinate. */
  float vertical = 0.0f;
};

/**
 * @brief Compact signatures extracted from one monitor frame.
 */
struct MonitorFeatures {
  /** Motion signature sampled inside the detected page box. */
  int8_t motion[application_config::MOTION_GRID_CELL_COUNT] = {};
  /** Page signature sampled inside the detected page box. */
  int8_t page[application_config::PAGE_GRID_CELL_COUNT] = {};
  /** Scene signature sampled across the whole sensor frame. */
  int8_t scene[application_config::PAGE_GRID_CELL_COUNT] = {};
  /** Bounding box of the detected page. */
  PageBox pageBox;
};
