#include "image_warping.h"

#include <math.h>

#include <Arduino.h>

namespace {

/**
 * @brief Samples one bilinearly interpolated color channel.
 *
 * @param topLeft Top-left source pixel.
 * @param topRight Top-right source pixel.
 * @param bottomLeft Bottom-left source pixel.
 * @param bottomRight Bottom-right source pixel.
 * @param channel Color channel index.
 * @param horizontalWeight Horizontal interpolation weight.
 * @param verticalWeight Vertical interpolation weight.
 * @return Interpolated channel value.
 */
uint8_t interpolateChannel(const uint8_t *topLeft, const uint8_t *topRight,
                           const uint8_t *bottomLeft,
                           const uint8_t *bottomRight, int channel,
                           float horizontalWeight, float verticalWeight) {
  const float topValue =
      topLeft[channel] + (topRight[channel] - topLeft[channel]) *
                             horizontalWeight;
  const float bottomValue =
      bottomLeft[channel] + (bottomRight[channel] - bottomLeft[channel]) *
                                horizontalWeight;
  return static_cast<uint8_t>(constrain(
      lroundf(topValue + (bottomValue - topValue) * verticalWeight), 0L, 255L));
}

}  // namespace

bool warpQuadColor(const uint8_t *source, int sourceWidth, int sourceHeight,
                   const QuadPoint &topLeft, const QuadPoint &topRight,
                   const QuadPoint &bottomRight, const QuadPoint &bottomLeft,
                   uint8_t *destination, int destinationWidth,
                   int destinationHeight) {
  if (source == nullptr || destination == nullptr || sourceWidth < 2 ||
      sourceHeight < 2 || destinationWidth < 2 || destinationHeight < 2) {
    return false;
  }
  for (int destinationY = 0; destinationY < destinationHeight; ++destinationY) {
    const float verticalRatio =
        static_cast<float>(destinationY) /
        static_cast<float>(destinationHeight - 1);
    for (int destinationX = 0; destinationX < destinationWidth;
         ++destinationX) {
      const float horizontalRatio =
          static_cast<float>(destinationX) /
          static_cast<float>(destinationWidth - 1);
      const float topX =
          topLeft.horizontal +
          (topRight.horizontal - topLeft.horizontal) * horizontalRatio;
      const float topY = topLeft.vertical +
                         (topRight.vertical - topLeft.vertical) *
                             horizontalRatio;
      const float bottomX =
          bottomLeft.horizontal +
          (bottomRight.horizontal - bottomLeft.horizontal) * horizontalRatio;
      const float bottomY = bottomLeft.vertical +
                            (bottomRight.vertical - bottomLeft.vertical) *
                                horizontalRatio;
      const float sourceX = topX + (bottomX - topX) * verticalRatio;
      const float sourceY = topY + (bottomY - topY) * verticalRatio;

      const int leftPixel =
          constrain(static_cast<int>(floorf(sourceX)), 0, sourceWidth - 1);
      const int topPixel =
          constrain(static_cast<int>(floorf(sourceY)), 0, sourceHeight - 1);
      const int rightPixel = min(leftPixel + 1, sourceWidth - 1);
      const int bottomPixel = min(topPixel + 1, sourceHeight - 1);
      const float horizontalWeight =
          constrain(sourceX - leftPixel, 0.0f, 1.0f);
      const float verticalWeight =
          constrain(sourceY - topPixel, 0.0f, 1.0f);

      const uint8_t *topLeftPixel =
          source +
          (static_cast<size_t>(topPixel) * sourceWidth + leftPixel) * 3;
      const uint8_t *topRightPixel =
          source +
          (static_cast<size_t>(topPixel) * sourceWidth + rightPixel) * 3;
      const uint8_t *bottomLeftPixel =
          source +
          (static_cast<size_t>(bottomPixel) * sourceWidth + leftPixel) * 3;
      const uint8_t *bottomRightPixel =
          source +
          (static_cast<size_t>(bottomPixel) * sourceWidth + rightPixel) * 3;
      uint8_t *destinationPixel =
          destination +
          (static_cast<size_t>(destinationY) * destinationWidth +
           destinationX) *
              3;
      for (int channel = 0; channel < 3; ++channel) {
        destinationPixel[channel] = interpolateChannel(
            topLeftPixel, topRightPixel, bottomLeftPixel, bottomRightPixel,
            channel, horizontalWeight, verticalWeight);
      }
    }
  }
  return true;
}
