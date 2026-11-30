#include "page_box_detector.h"

#include <Arduino.h>

#include "gray_image.h"

namespace {

/** @brief Width of the reduced grayscale edge map used for the gutter search. */
constexpr int SPINE_GRID_WIDTH = 160;

/** @brief Height of the reduced grayscale edge map used for the gutter search. */
constexpr int SPINE_GRID_HEIGHT = 120;

/** @brief Vertical center of the reduced edge map. */
constexpr int SPINE_GRID_CENTER_Y = SPINE_GRID_HEIGHT / 2;

/** @brief Minimum page height accepted by the detector. */
constexpr int MINIMUM_PAGE_HEIGHT_DIVISOR = 5;

/** @brief Minimum page width accepted by the detector. */
constexpr int MINIMUM_PAGE_WIDTH_DIVISOR = 5;

/** @brief Minimum page area ratio accepted by the detector. */
constexpr float MINIMUM_PAGE_AREA_RATIO = 0.10f;

/** @brief Threshold used to normalize the gutter score into a confidence. */
constexpr float SPINE_SCORE_CONFIDENCE_DIVISOR = 900.0f;

/** @brief Minimum gutter score accepted as valid. */
constexpr float SPINE_VALID_MINIMUM_SCORE = 360.0f;

/**
 * @brief Estimates the gutter slope and intercept on a reduced edge map.
 *
 * @param edgeMap Grayscale horizontal edge map.
 * @param width Source frame width in pixels.
 * @param pageBox Page bounding box used to reject implausible gutters.
 * @param box Output box updated with the gutter estimate.
 */
void detectSpineLine(const uint8_t *edgeMap, int width, const PageBox &pageBox,
                     PageBox &box) {
  float bestScore = 0.0f;
  int bestIntercept = 0;
  int bestSlopeQuarter = 0;
  for (int slopeQuarter = -64; slopeQuarter <= 64; slopeQuarter += 8) {
    for (int intercept = 56; intercept <= 104; ++intercept) {
      uint32_t score = 0;
      for (int gridY = 0; gridY < SPINE_GRID_HEIGHT; ++gridY) {
        const int gridX =
            constrain(intercept + (slopeQuarter * (gridY - SPINE_GRID_CENTER_Y)) /
                                     256,
                      1, SPINE_GRID_WIDTH - 2);
        score += edgeMap[gridY * SPINE_GRID_WIDTH + gridX];
      }
      if (static_cast<float>(score) > bestScore) {
        bestScore = static_cast<float>(score);
        bestIntercept = intercept;
        bestSlopeQuarter = slopeQuarter;
      }
    }
  }
  box.spineIntercept =
      bestIntercept * static_cast<float>(width) / SPINE_GRID_WIDTH;
  box.spineSlope = static_cast<float>(bestSlopeQuarter) / 256.0f;
  const float boxWidth = static_cast<float>(pageBox.right - pageBox.left);
  const float interceptInsideBox = box.spineIntercept - pageBox.left;
  box.spineConfidence =
      min(1.0f, bestScore / SPINE_SCORE_CONFIDENCE_DIVISOR);
  box.spineValid =
      bestScore >= SPINE_VALID_MINIMUM_SCORE && abs(bestSlopeQuarter) < 56 &&
      boxWidth >= 20.0f && interceptInsideBox >= boxWidth * 0.25f &&
      interceptInsideBox <= boxWidth * 0.75f;
}

}  // namespace

PageBox detectPageBox(const uint8_t *colorBuffer, int width, int height) {
  PageBox box;
  uint64_t sum = 0;
  uint8_t maximum = 0;
  uint32_t samples = 0;
  for (int y = 0; y < height; y += 2) {
    for (int x = 0; x < width; x += 2) {
      const uint8_t gray = readGrayPixel(colorBuffer, width, x, y);
      sum += gray;
      maximum = max(maximum, gray);
      ++samples;
    }
  }
  if (samples == 0) {
    return box;
  }

  const int mean = static_cast<int>(sum / samples);
  const int threshold =
      constrain(mean + (maximum - mean) * 35 / 100, 105, 220);
  const int rowMinimum = max(8, width / 7);
  int top = -1;
  int bottom = -1;
  for (int y = 0; y < height; y += 2) {
    int brightSamples = 0;
    for (int x = 0; x < width; x += 2) {
      if (readGrayPixel(colorBuffer, width, x, y) >= threshold) {
        brightSamples += 2;
      }
    }
    if (brightSamples >= rowMinimum) {
      if (top < 0) {
        top = y;
      }
      bottom = y;
    }
  }
  if (top < 0 || bottom - top < height / MINIMUM_PAGE_HEIGHT_DIVISOR) {
    return box;
  }

  const int columnMinimum = max(6, (bottom - top + 1) / 7);
  int left = -1;
  int right = -1;
  for (int x = 0; x < width; x += 2) {
    int brightSamples = 0;
    for (int y = top; y <= bottom; y += 2) {
      if (readGrayPixel(colorBuffer, width, x, y) >= threshold) {
        brightSamples += 2;
      }
    }
    if (brightSamples >= columnMinimum) {
      if (left < 0) {
        left = x;
      }
      right = x;
    }
  }
  if (left < 0 || right - left < width / MINIMUM_PAGE_WIDTH_DIVISOR) {
    return box;
  }

  const int insetX = max(2, (right - left) / 50);
  const int insetY = max(2, (bottom - top) / 50);
  box.left = constrain(left + insetX, 0, width - 2);
  box.top = constrain(top + insetY, 0, height - 2);
  box.right = constrain(right - insetX, box.left + 1, width - 1);
  box.bottom = constrain(bottom - insetY, box.top + 1, height - 1);
  const float areaRatio =
      static_cast<float>((box.right - box.left + 1) *
                         (box.bottom - box.top + 1)) /
      static_cast<float>(width * height);
  box.confidence = min(1.0f, areaRatio / 0.55f);
  box.valid = areaRatio >= MINIMUM_PAGE_AREA_RATIO;

  // Approximate the book gutter with a low-cost line search on a reduced
  // grayscale edge map. This only runs on the QVGA monitor frame, never on the
  // full-resolution capture.
  if (box.valid && width >= SPINE_GRID_WIDTH && height >= SPINE_GRID_HEIGHT) {
    static uint8_t edgeMap[SPINE_GRID_WIDTH * SPINE_GRID_HEIGHT];
    for (int gridY = 0; gridY < SPINE_GRID_HEIGHT; ++gridY) {
      const int pixelY =
          min(height - 1, gridY * height / SPINE_GRID_HEIGHT);
      for (int gridX = 0; gridX < SPINE_GRID_WIDTH; ++gridX) {
        const int pixelX = gridX * width / SPINE_GRID_WIDTH;
        const int leftPixel = max(0, pixelX - max(1, width / 160));
        const int rightPixel =
            min(width - 1, pixelX + max(1, width / 160));
        const int leftGray =
            static_cast<int>(readGrayPixel(colorBuffer, width, leftPixel, pixelY));
        const int rightGray = static_cast<int>(
            readGrayPixel(colorBuffer, width, rightPixel, pixelY));
        edgeMap[gridY * SPINE_GRID_WIDTH + gridX] =
            static_cast<uint8_t>(rightGray > leftGray ? rightGray - leftGray
                                                      : leftGray - rightGray);
      }
    }
    detectSpineLine(edgeMap, width, box, box);
  }
  return box;
}
