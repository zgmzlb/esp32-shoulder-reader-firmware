#pragma once

#include <math.h>
#include <stdint.h>

#include <Arduino.h>

#include "reader_types.h"

/**
 * @file gray_image.h
 * @brief Grayscale sampling and compact image signature helpers.
 */

/**
 * @brief Reads one pixel from an RGB888 buffer and converts it to grayscale.
 *
 * @param colorBuffer RGB888 source buffer.
 * @param width Source buffer width in pixels.
 * @param x Horizontal pixel coordinate.
 * @param y Vertical pixel coordinate.
 * @return Grayscale value using the standard luma coefficients.
 */
uint8_t readGrayPixel(const uint8_t *colorBuffer, int width, int x, int y);

/**
 * @brief Builds a normalized grayscale signature over a page box.
 *
 * Each grid cell averages a few samples, then the whole grid is centered on
 * zero and scaled by its standard deviation. The normalization keeps the
 * signature comparable when overall lighting changes.
 *
 * @tparam GRID_WIDTH Signature width in cells.
 * @tparam GRID_HEIGHT Signature height in cells.
 * @param colorBuffer RGB888 source buffer.
 * @param width Source buffer width in pixels.
 * @param height Source buffer height in pixels.
 * @param pageBox Region of the source buffer to sample.
 * @param output Destination signature buffer.
 */
template <int GRID_WIDTH, int GRID_HEIGHT>
void buildNormalizedGrid(const uint8_t *colorBuffer, int width, int height,
                         const PageBox &pageBox,
                         int8_t (&output)[GRID_WIDTH * GRID_HEIGHT]) {
  int16_t rawValues[GRID_WIDTH * GRID_HEIGHT];
  int32_t total = 0;
  const int cropWidth = pageBox.right - pageBox.left + 1;
  const int cropHeight = pageBox.bottom - pageBox.top + 1;

  for (int gridY = 0; gridY < GRID_HEIGHT; ++gridY) {
    const int cellTop =
        pageBox.top + gridY * cropHeight / GRID_HEIGHT;
    const int cellBottom =
        pageBox.top + (gridY + 1) * cropHeight / GRID_HEIGHT;
    for (int gridX = 0; gridX < GRID_WIDTH; ++gridX) {
      const int cellLeft =
          pageBox.left + gridX * cropWidth / GRID_WIDTH;
      const int cellRight =
          pageBox.left + (gridX + 1) * cropWidth / GRID_WIDTH;
      uint32_t sum = 0;
      uint32_t sampleCount = 0;
      const int stepX = max(1, (cellRight - cellLeft) / 3);
      const int stepY = max(1, (cellBottom - cellTop) / 3);
      for (int y = cellTop; y < max(cellTop + 1, cellBottom); y += stepY) {
        for (int x = cellLeft; x < max(cellLeft + 1, cellRight); x += stepX) {
          sum += readGrayPixel(colorBuffer, width, min(x, width - 1),
                               min(y, height - 1));
          ++sampleCount;
        }
      }
      const int value = sampleCount ? static_cast<int>(sum / sampleCount) : 0;
      rawValues[gridY * GRID_WIDTH + gridX] = value;
      total += value;
    }
  }

  constexpr int cellCount = GRID_WIDTH * GRID_HEIGHT;
  const float mean = static_cast<float>(total) / cellCount;
  float variance = 0.0f;
  for (int index = 0; index < cellCount; ++index) {
    const float delta = rawValues[index] - mean;
    variance += delta * delta;
  }
  const float standardDeviation = sqrtf(variance / cellCount);
  const float scale =
      standardDeviation > 2.0f ? 32.0f / standardDeviation : 1.0f;
  for (int index = 0; index < cellCount; ++index) {
    output[index] = static_cast<int8_t>(
        constrain(lroundf((rawValues[index] - mean) * scale), -127L, 127L));
  }
}

/**
 * @brief Computes the minimum mean absolute difference over small shifts.
 *
 * Allowing a small translation makes the comparison tolerant of hand movement
 * between frames without matching genuinely different page content.
 *
 * @param firstSignature First normalized signature.
 * @param secondSignature Second normalized signature.
 * @param width Signature width in cells.
 * @param height Signature height in cells.
 * @param maximumShift Maximum translation tested in each direction.
 * @return Distance in the range 0.0 to 10.0, where lower is more similar.
 */
float computeShiftedDistance(const int8_t *firstSignature,
                             const int8_t *secondSignature, int width,
                             int height, int maximumShift);
