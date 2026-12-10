#include "sabre/core/core.h"
#include "sabre/core/image.h"
#include "sabre/render/init.h"
#include "sabre/render/texture.h"
#include "sabre/render/window.h"
#include "sabre/tools/debug.h"
#include "sabre/ui/imgui.h"
#include <SDL3/SDL.h>
#include <cstdint>
#include <imgui.h>
#include <iostream>
#include <vector>

namespace {

constexpr uint32_t PackRGBA(uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255) {
  return (static_cast<uint32_t>(a) << 24) | (static_cast<uint32_t>(b) << 16) |
         (static_cast<uint32_t>(g) << 8) | static_cast<uint32_t>(r);
}

struct DemoControlState {
  bool animatePattern = true;
  bool autoRotate = true;
  float rotationSpeed = 45.0f; // degrees per second
};

void DrawTextureInspector(sabre::render::TextureRectSystem &sys,
                          uint32_t texHandle, DemoControlState &state) {
  ImGui::SetNextWindowPos(ImVec2(16.0f, 16.0f), ImGuiCond_FirstUseEver);
  ImGui::SetNextWindowSize(ImVec2(320.0f, 260.0f), ImGuiCond_FirstUseEver);
  ImGui::SetNextWindowBgAlpha(0.85f);

  if (!ImGui::Begin("Procedural Texture Inspector")) {
    ImGui::End();
    return;
  }

  // FIX: Use templated getSlot<TextureRectSystem> instead of non-template
  // getSlot.
  const uint32_t slot =
      sabre::core::getSlot<sabre::render::TextureRectSystem>(sys, texHandle);
  if (slot != sabre::render::kInvalidSlot) {
    ImGui::Text("Handle: %u  |  Slot: %u  |  Size: %ux%u", texHandle, slot,
                sys.width[slot], sys.height[slot]);
    ImGui::Separator();

    bool visible = sys.isRendered[slot];
    if (ImGui::Checkbox("Render Texture", &visible)) {
      sys.isRendered[slot] = visible;
    }

    ImGui::Checkbox("Animate XOR Pattern", &state.animatePattern);
    ImGui::Checkbox("Auto Rotate", &state.autoRotate);
    if (state.autoRotate) {
      ImGui::SliderFloat("Spin Speed (deg/s)", &state.rotationSpeed, -360.0f,
                         360.0f);
    }

    ImGui::Separator();
    auto &t = sys.transform[slot];
    ImGui::DragFloat2("Position (X, Y)", &t.x, 1.0f);
    ImGui::SliderFloat("Rotation (deg)", &t.rot, -360.0f, 360.0f);
    ImGui::DragFloat2("Scale (X, Y)", &t.scaleX, 0.05f, 0.1f, 20.0f);
  }

  ImGui::End();
}

} // namespace

int main() {
  // 1. Initialize core context
  sabre::core::GlobalContext gctx{};
  gctx.defaultFilterMode = sabre::core::TextureFilterMode::NEAREST;
  gctx.sdl_flags = SDL_INIT_VIDEO;
  gctx.project_dir = "/Users/blockgenie/Documents/_divinematrix/rapier/";

  if (!sabre::core::Init(gctx)) {
    std::cerr << "Init failed: " << SDL_GetError() << "\n";
    return 1;
  }

  // 2. Create window & OpenGL context via WindowSystemData
  sabre::render::WindowSystemData windowSystem{};
  const uint32_t winId =
      sabre::render::CreateWindow(windowSystem, "Sabre Procedural Texture Demo",
                                  960, 600, SDL_WINDOW_RESIZABLE);

  if (winId == sabre::render::kInvalidWindowID) {
    sabre::core::Quit();
    return 1;
  }

  SDL_Window *window = windowSystem.window_pool[winId].handle;
  SDL_GLContext glContext = windowSystem.window_pool[winId].gl_context;

  // 3. Initialize ImGui via our clean helper
  if (!sabre::ui::InitImGui(window, glContext)) {
    std::cerr << "InitImGui failed\n";
    sabre::render::DestroyWindow(windowSystem, winId);
    sabre::core::Quit();
    return 1;
  }

  // 4. Create the 64x64 procedural texture inside TextureRectSystem
  constexpr uint32_t kTexWidth = 64;
  constexpr uint32_t kTexHeight = 64;

  sabre::render::TextureRectSystem texSystem{};
  const uint32_t texHandle =
      sabre::render::CreateTextureRect(gctx, texSystem, kTexWidth, kTexHeight);

  std::vector<uint32_t> pixelBuffer(kTexWidth * kTexHeight, 0xFF000000u);

  // Set initial transform (centered in the right half of the 960x600 window,
  // scaled 5x to match your old 320x320 renderRect)
  // FIX: Use templated getSlot<TextureRectSystem> for initial transform setup.
  const uint32_t initialSlot =
      sabre::core::getSlot<sabre::render::TextureRectSystem>(texSystem,
                                                             texHandle);
  if (initialSlot != sabre::render::kInvalidSlot) {
    texSystem.isRendered[initialSlot] = true;
    auto &t = texSystem.transform[initialSlot];
    t.x = 600.0f;
    t.y = 300.0f;
    t.rot = 0.0f;
    t.scaleX = 5.0f;
    t.scaleY = 5.0f;
  }

  uint8_t framePhase = 0;
  bool isRunning = true;
  SDL_Event event{};
  DemoControlState controlState{};

  uint64_t lastCounter = SDL_GetPerformanceCounter();
  const double perfFreq = static_cast<double>(SDL_GetPerformanceFrequency());

  // 5. Main loop
  while (isRunning) {
    sabre::debug::Profiler::Get().BeginFrame();

    const uint64_t nowCounter = SDL_GetPerformanceCounter();
    const float dt = static_cast<float>((nowCounter - lastCounter) / perfFreq);
    lastCounter = nowCounter;

    while (SDL_PollEvent(&event)) {
      sabre::ui::ProcessImGuiEvent(event);
      if (event.type == SDL_EVENT_QUIT) {
        isRunning = false;
      } else if (event.type == SDL_EVENT_KEY_DOWN &&
                 event.key.key == SDLK_ESCAPE) {
        isRunning = false;
      }
    }

    // Update rotation transform
    // FIX: Use templated getSlot<TextureRectSystem> inside the frame loop.
    const uint32_t slot =
        sabre::core::getSlot<sabre::render::TextureRectSystem>(texSystem,
                                                               texHandle);
    if (slot != sabre::render::kInvalidSlot && controlState.autoRotate) {
      texSystem.transform[slot].rot += controlState.rotationSpeed * dt;
      if (texSystem.transform[slot].rot > 360.0f) {
        texSystem.transform[slot].rot -= 360.0f;
      } else if (texSystem.transform[slot].rot < -360.0f) {
        texSystem.transform[slot].rot += 360.0f;
      }
    }

    // CPU Procedural XOR Pixel Generation + GPU Upload
    {
      SABRE_PROFILE_SCOPE("CPU Gen + Upload");
      if (controlState.animatePattern) {
        for (uint32_t yCoord = 0; yCoord < kTexHeight; ++yCoord) {
          for (uint32_t xCoord = 0; xCoord < kTexWidth; ++xCoord) {
            const uint8_t redVal =
                static_cast<uint8_t>((xCoord ^ yCoord) + framePhase);
            const uint8_t greenVal =
                static_cast<uint8_t>(xCoord * 4 + framePhase);
            const uint8_t blueVal = static_cast<uint8_t>(yCoord * 4);

            pixelBuffer[static_cast<size_t>(yCoord) * kTexWidth + xCoord] =
                PackRGBA(redVal, greenVal, blueVal, 255);
          }
        }
        ++framePhase;
        sabre::render::setTextureBuffer(texSystem, pixelBuffer, texHandle);
      }
    }

    // Render all active textures in TextureRectSystem
    {
      SABRE_PROFILE_SCOPE("RenderTextureRects");
      sabre::render::RenderTextureRects(gctx, window, texSystem);
    }

    // Build & render ImGui Inspector + Profiler
    {
      SABRE_PROFILE_SCOPE("ImGui Debug UI");
      sabre::ui::BeginImGuiFrame();
      DrawTextureInspector(texSystem, texHandle, controlState);
      sabre::debug::Profiler::Get().DrawImGuiWindow();
      sabre::ui::EndImGuiFrame();
    }

    sabre::debug::Profiler::Get().EndFrame();
    SDL_GL_SwapWindow(window);
  }

  // 6. Clean shutdown
  sabre::render::shutdownTextureRectRenderer();
  sabre::render::destroyTextureRect(texSystem, texHandle);

  sabre::ui::ShutdownImGui();
  sabre::render::DestroyWindow(windowSystem, winId);
  sabre::core::Quit();

  return 0;
}
