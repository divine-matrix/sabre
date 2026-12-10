#pragma once

#include <SDL3/SDL_init.h>
#include <cstdint>
#include <iostream>
#include <string>
#include <vector>
namespace sabre::core {

struct TextureBuffer {
  std::vector<uint32_t> buffer;
};

constexpr uint32_t kInvalidSlot = std::numeric_limits<uint32_t>::max();
constexpr uint32_t kInvalidHandle = std::numeric_limits<uint32_t>::max();

// Filter mode for scaling textures
enum TextureFilterMode { NEAREST, LINEAR, BILINEAR };

// Sabre global context data and functions
struct GlobalContext {
  TextureFilterMode defaultFilterMode;
  // initialisation values
  SDL_InitFlags sdl_flags;
  // file loading settings
  std::string project_dir = "./";
};

struct Transform {
  float x;
  float y;
  float z;
  float rot;
  float scaleX;
  float scaleY;
};

struct Point2D {
  float x;
  float y;
};

struct Vector2 {
  float x;
  float y;
};

template <typename T> uint32_t getFreeHandle(T &sys) {
  uint32_t handleId = kInvalidHandle;

  if (!sys.freeHandles.empty()) {
    handleId = sys.freeHandles.back();
    sys.freeHandles.pop_back();
  } else {
    if (sys.currentHandle == kInvalidHandle) {
      return kInvalidHandle;
    }
    handleId = sys.currentHandle;
    ++sys.currentHandle;
  }

  const uint32_t newSlotIndex = static_cast<uint32_t>(sys.slotToHandle.size());

  if (handleId >= sys.handleToSlot.size()) {
    sys.handleToSlot.resize(static_cast<size_t>(handleId) + 1, kInvalidSlot);
  }
  sys.handleToSlot[handleId] = newSlotIndex;

  if (newSlotIndex >= sys.slotToHandle.size()) {
    sys.slotToHandle.resize(static_cast<size_t>(newSlotIndex) + 1,
                            kInvalidHandle);
  }
  sys.slotToHandle[newSlotIndex] = handleId;

  return handleId;
}

template <typename T> void releaseHandle(T &sys, uint32_t handle) {
  if (handle >= sys.handleToSlot.size()) {
    std::cout << "releaseTextureHandle: Handle " << handle << " does not exist."
              << std::endl;
    return;
  }

  const uint32_t slot = sys.handleToSlot[handle];
  if (slot == kInvalidSlot) {
    return;
  }

  if (slot < sys.slotToHandle.size()) {
    sys.slotToHandle[slot] = kInvalidHandle;
  }
  sys.handleToSlot[handle] = kInvalidSlot;
  sys.freeHandles.push_back(handle);
}

template <typename T> uint32_t getSlot(T &sys, uint32_t handle) {
  if (handle >= sys.handleToSlot.size()) {
    std::cout << "Handle does not have correlated slot" << std::endl;
    return kInvalidSlot;
  }

  const uint32_t slotIndex = sys.handleToSlot[handle];
  if (slotIndex == kInvalidSlot || slotIndex >= sys.slotToHandle.size() ||
      sys.slotToHandle[slotIndex] != handle) {
    return kInvalidSlot;
  }

  return slotIndex;
}

template <typename T> uint32_t getHandle(T &texSystem, uint32_t slot) {
  if (slot >= texSystem.slotToHandle.size()) {
    return kInvalidHandle;
  }
  return texSystem.slotToHandle[slot];
}
void ensureDefaultShaders(GlobalContext gctx);

std::string loadFile(GlobalContext gctx, const std::string &path);
void saveFile(GlobalContext gctx, const std::string path,
              const std::string file);

} // namespace sabre::core

namespace sabre::log {

void error(std::string message);
void error(std::string message, int code);

void warn(std::string message);

void info(std::string message);

} // namespace sabre::log
