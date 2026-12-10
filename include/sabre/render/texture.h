#pragma once

#include "sabre/core/core.h"
#include <GL/glew.h>
#include <SDL3/SDL.h>
#include <cstddef>
#include <cstdint>
#include <imgui.h>
#include <limits>
#include <utility>
#include <vector>

namespace sabre::render {

constexpr uint32_t kInvalidSlot = std::numeric_limits<uint32_t>::max();
constexpr uint32_t kInvalidHandle = std::numeric_limits<uint32_t>::max();

struct TextureRectSystem {
  // Handle helper values
  uint32_t currentHandle = 0;
  std::vector<uint32_t> freeHandles;
  std::vector<uint32_t> handleToSlot;
  std::vector<uint32_t> slotToHandle;
  // NOTE: Basic metadata for texture
  std::vector<core::Transform> transform;
  std::vector<uint32_t> width;
  std::vector<uint32_t> height;
  std::vector<sabre::core::TextureFilterMode> filterMode;
  std::vector<bool> isDirty;
  std::vector<bool> isRendered;
  // NOTE: Texture buffer stuff
  std::vector<core::TextureBuffer> buffers;
  // Currently unused
  // std::vector<uint32_t> bufferIndex;
  std::vector<GLuint> glTextureId;
};
struct RenderRect {
  float x = 0.0f;
  float y = 0.0f;
  float width = 0.0f;
  float height = 0.0f;
};

// Deprecated. DO NOT USE
struct TextureRect {
  uint32_t width = 0;
  uint32_t height = 0;
  sabre::core::TextureFilterMode filterMode =
      sabre::core::TextureFilterMode::NEAREST;
  std::vector<uint32_t> textureBuffer;
  RenderRect renderRect{};
  GLuint glTextureId = 0;
  bool isDirty = true;
  uint32_t systemId;
};

// ===== System Dynamic Helper Function ======

// Gets a free texture handle/id that can be used to access textures in a
// TextureRectSystem
uint32_t getFreeTextureHandle(TextureRectSystem &sys);
// Deletes texture handle, and recycles it
void releaseTextureHandle(TextureRectSystem &sys, uint32_t handle);
// Returns a slot index based on handle
uint32_t getSlot(TextureRectSystem &sys, uint32_t handle);
// Returns handle based on slot index
uint32_t getHandle(TextureRectSystem &sys, uint32_t slot);

// ===== Other ======

uint32_t CreateTextureRect(sabre::core::GlobalContext &gctx,
                           TextureRectSystem &sys, uint32_t width,
                           uint32_t height);

TextureRect getData(uint32_t idx);

void setTextureBuffer(TextureRectSystem &sys,
                      const std::vector<uint32_t> buffer, uint32_t idx);

void uploadTextureBuffer(TextureRectSystem &sys, uint32_t id);

void RenderTextureRect(const sabre::core::GlobalContext &gctx,
                       SDL_Window *window, TextureRectSystem &sys, uint32_t id);

void RenderTextureRects(const sabre::core::GlobalContext &gctx,
                        SDL_Window *window, TextureRectSystem &sys);

void shutdownTextureRectRenderer();

void destroyTextureRect(TextureRectSystem &sys, uint32_t id);

} // namespace sabre::render
