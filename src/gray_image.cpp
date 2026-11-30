#include "gray_image.h"

uint8_t readGrayPixel(const uint8_t *colorBuffer, int width, int x, int y) {
  const uint8_t *pixel =
      colorBuffer + (static_cast<size_t>(y) * width + x) * 3;
  return static_cast<uint8_t>((static_cast<uint16_t>(pixel[0]) * 77 +
                               static_cast<uint16_t>(pixel[1]) * 150 +
                               static_cast<uint16_t>(pixel[2]) * 29) >>
                              8);
}

float computeShiftedDistance(const int8_t *firstSignature,
                             const int8_t *secondSignature, int width,
                             int height, int maximumShift) {
  float bestDistance = 10.0f;
  for (int verticalShift = -maximumShift; verticalShift <= maximumShift;
       ++verticalShift) {
    for (int horizontalShift = -maximumShift; horizontalShift <= maximumShift;
         ++horizontalShift) {
      uint32_t difference = 0;
      uint32_t sampleCount = 0;
      for (int y = max(0, -verticalShift);
           y < min(height, height - verticalShift); ++y) {
        for (int x = max(0, -horizontalShift);
             x < min(width, width - horizontalShift); ++x) {
          const int value =
              static_cast<int>(firstSignature[y * width + x]) -
              static_cast<int>(
                  secondSignature[(y + verticalShift) * width +
                                  (x + horizontalShift)]);
          difference += static_cast<uint32_t>(value < 0 ? -value : value);
          ++sampleCount;
        }
      }
      if (sampleCount > 0) {
        const float distance =
            static_cast<float>(difference) / (sampleCount * 64.0f);
        if (distance < bestDistance) {
          bestDistance = distance;
        }
      }
    }
  }
  return bestDistance;
}
