#pragma once

#include "sabre/core/core.h"
#include <cstdint>
#include <string>
#include <vector>

namespace sabre::core {

// ImageResource
struct ImageResourceSystem {

  // Handle utilities
  uint32_t currentHandle = 0;
  std::vector<uint32_t> freeHandles;
  std::vector<uint32_t> handleToSlot;
  std::vector<uint32_t> slotToHandle;

  // Data
  std::vector<std::string> filePath;
  std::vector<core::TextureBuffer> buffer;
  std::vector<int> width, height;
};

struct ImageRectSystem {
  uint32_t currentHandle = 0;
  std::vector<uint32_t> freeHandles;
  std::vector<uint32_t> handleToSlot;
  std::vector<uint32_t> slotToHandle;

  std::vector<uint32_t> textureRectHandle;
  std::vector<uint32_t> imageResourceHandle;
  std::vector<bool> isDirty;
  std::vector<bool> isRendered;
};

uint32_t loadImage(GlobalContext gctx, ImageResourceSystem &sys,
                   std::string path);
void destroyImage(ImageResourceSystem &sys, uint32_t handle);

} // namespace sabre::core
