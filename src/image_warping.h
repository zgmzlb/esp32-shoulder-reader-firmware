#pragma once

#include <stdint.h>

#include "reader_types.h"

/**
 * @file image_warping.h
 * @brief Lightweight quad resampling for local page flattening.
 */

/**
 * @brief Resamples a source quadrilateral into an axis-aligned image.
 *
 * Bilinear interpolation avoids pulling OpenCV and a homography matrix onto the
 * device. The monitor detector currently supplies an axis-aligned quad, but the
 * function is independent of that assumption so a future edge detector can
 * provide tilted corners without changing the capture pipeline.
 *
 * @param source RGB888 source buffer.
 * @param sourceWidth Source width in pixels.
 * @param sourceHeight Source height in pixels.
 * @param topLeft Source coordinate of the destination top-left corner.
 * @param topRight Source coordinate of the destination top-right corner.
 * @param bottomRight Source coordinate of the destination bottom-right corner.
 * @param bottomLeft Source coordinate of the destination bottom-left corner.
 * @param destination RGB888 destination buffer.
 * @param destinationWidth Destination width in pixels.
 * @param destinationHeight Destination height in pixels.
 * @return True when the destination buffer was filled.
 */
bool warpQuadColor(const uint8_t *source, int sourceWidth, int sourceHeight,
                   const QuadPoint &topLeft, const QuadPoint &topRight,
                   const QuadPoint &bottomRight, const QuadPoint &bottomLeft,
                   uint8_t *destination, int destinationWidth,
                   int destinationHeight);
