#pragma once

#include <stdint.h>

#include "reader_types.h"

/**
 * @file page_box_detector.h
 * @brief Detects the bright page rectangle in a monitor frame.
 */

/**
 * @brief Detects the page bounding box and estimates the book gutter.
 *
 * The detector is deliberately cheap: it samples the monitor frame on a sparse
 * grid, finds the bright connected region and then runs a small line search for
 * the gutter. It never allocates memory and is safe to call for every frame.
 *
 * @param colorBuffer RGB888 monitor frame.
 * @param width Frame width in pixels.
 * @param height Frame height in pixels.
 * @return Detected page box; check PageBox::valid before using it.
 */
PageBox detectPageBox(const uint8_t *colorBuffer, int width, int height);
