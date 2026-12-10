#include "sabre/core/image.h"
#include "sabre/core/core.h"
#include <algorithm>
#include <cstdint>
#include <iostream>

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

namespace sabre::core {

uint32_t loadImage(GlobalContext gctx, ImageResourceSystem &sys,
                   std::string path) {
  const uint32_t handle = getFreeHandle<ImageResourceSystem>(sys);
  const uint32_t slot = getSlot<ImageResourceSystem>(sys, handle);

  int channels = 0;
  int width = 0;
  int height = 0;
  constexpr int desiredChannels = 4;

  const std::string fullPath = gctx.project_dir + path;
  stbi_uc *rawPixels =
      stbi_load(fullPath.c_str(), &width, &height, &channels, desiredChannels);

  if (!rawPixels) {
    releaseHandle<ImageResourceSystem>(sys, handle);
    std::cout << "Failed to load image at path: " << fullPath << std::endl;
    // NOTE: Return kInvalidHandle instead of -1 for unsigned handle types.
    return kInvalidHandle;
  }

  const size_t slotSize = static_cast<size_t>(slot) + 1;
  if (sys.buffer.size() < slotSize) {
    // NOTE: Grow capacity geometrically before resizing slot vectors to
    // slotSize.
    const size_t nextCapacity = std::max(slotSize, sys.buffer.capacity() * 2);
    sys.buffer.reserve(nextCapacity);
    sys.width.reserve(nextCapacity);
    sys.height.reserve(nextCapacity);

    sys.buffer.resize(slotSize);
    sys.width.resize(slotSize);
    sys.height.resize(slotSize);
  }

  sys.width[slot] = width;
  sys.height[slot] = height;

  const size_t pixelCount = static_cast<size_t>(sys.width[slot]) *
                            static_cast<size_t>(sys.height[slot]);

  // NOTE: Clear stale pixels if a slot is reused and reserve exact pixel
  // capacity.
  auto &pixelVec = sys.buffer[slot].buffer;
  pixelVec.clear();
  pixelVec.reserve(pixelCount);

  for (size_t i = 0; i < pixelCount; ++i) {
    const size_t baseIndex = i * static_cast<size_t>(desiredChannels);
    const uint32_t red = rawPixels[baseIndex + 0];
    const uint32_t green = rawPixels[baseIndex + 1];
    const uint32_t blue = rawPixels[baseIndex + 2];
    const uint32_t alpha = rawPixels[baseIndex + 3];

    // NOTE: Pack RGBA channels in little-endian byte order (R in LSB, A in
    // MSB).
    const uint32_t packedPixel =
        red | (green << 8) | (blue << 16) | (alpha << 24);
    pixelVec.push_back(packedPixel);
  }

  stbi_image_free(rawPixels);
  return handle;
}

void destroyImage(ImageResourceSystem &sys, uint32_t handle) {
  const uint32_t slot = getSlot<ImageResourceSystem>(sys, handle);
  if (slot == kInvalidSlot) {
    return;
  }

  // NOTE: Reset slot metadata and release CPU pixel memory before recycling
  // handle.
  if (static_cast<size_t>(slot) < sys.buffer.size()) {
    sys.buffer[slot].buffer.clear();
  }
  if (static_cast<size_t>(slot) < sys.width.size()) {
    sys.width[slot] = 0;
  }
  if (static_cast<size_t>(slot) < sys.height.size()) {
    sys.height[slot] = 0;
  }

  releaseHandle<ImageResourceSystem>(sys, handle);
}

} // namespace sabre::core
