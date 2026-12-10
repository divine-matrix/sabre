#include "sabre/core/core.h"
#include "sabre/core/image.h"
#include "sabre/render/init.h"
#include "sabre/render/texture.h"
#include "sabre/render/window.h"
#include <SDL3/SDL.h>
#include <cstdint>
#include <iostream>
#include <string>

int main(int argc, char *argv[]) {
  (void)argc;
  (void)argv;

  sabre::core::GlobalContext gctx{};
  // NOTE: Set project root and SDL_INIT_VIDEO before Init so GL 4.1 Core
  // attributes succeed.
  gctx.project_dir = "/Users/blockgenie/Documents/_divinematrix/rapier/";
  gctx.sdl_flags = SDL_INIT_VIDEO;

  if (!sabre::core::Init(gctx)) {
    std::cerr << "Failed to initialize Sabre core\n";
    return 1;
  }

  sabre::render::WindowSystemData windowSystem{};
  const uint32_t winId = sabre::render::CreateWindow(
      windowSystem, "Sabre - ImageRect", 1280, 720, SDL_WINDOW_RESIZABLE);
  if (winId == sabre::render::kInvalidWindowID ||
      winId >= windowSystem.window_pool.size()) {
    std::cerr << "Failed to create window\n";
    sabre::core::Quit();
    return 1;
  }

  SDL_Window *window = windowSystem.window_pool[winId].handle;

  sabre::core::ImageResourceSystem imgSys{};
  const std::string spritePath = "assets/sprites/test.png";
  const uint32_t imgHandle = sabre::core::loadImage(gctx, imgSys, spritePath);
  if (imgHandle == sabre::core::kInvalidHandle) {
    std::cerr << "Failed to load image: " << spritePath << "\n";
    sabre::render::DestroyWindow(windowSystem, winId);
    sabre::core::Quit();
    return 1;
  }

  const uint32_t imgSlot =
      sabre::core::getSlot<sabre::core::ImageResourceSystem>(imgSys, imgHandle);
  const uint32_t imgWidth = imgSys.width[imgSlot];
  const uint32_t imgHeight = imgSys.height[imgSlot];

  sabre::render::TextureRectSystem texRectSys{};
  const uint32_t rectHandle =
      sabre::render::CreateTextureRect(gctx, texRectSys, imgWidth, imgHeight);
  if (rectHandle == sabre::render::kInvalidHandle) {
    std::cerr << "Failed to create TextureRect\n";
    sabre::core::destroyImage(imgSys, imgHandle);
    sabre::render::DestroyWindow(windowSystem, winId);
    sabre::core::Quit();
    return 1;
  }

  sabre::render::setTextureBuffer(texRectSys, imgSys.buffer[imgSlot].buffer,
                                  rectHandle);

  // NOTE: Position sprite with non-zero offset and render at 10x scale.
  const uint32_t rectSlot =
      sabre::core::getSlot<sabre::render::TextureRectSystem>(texRectSys,
                                                             rectHandle);
  constexpr float renderScale = 2.0f;
  if (rectSlot != sabre::render::kInvalidSlot &&
      rectSlot < texRectSys.transform.size()) {
    const float scaledHalfW = static_cast<float>(imgWidth) * renderScale * 0.5f;
    const float scaledHalfH =
        static_cast<float>(imgHeight) * renderScale * 0.5f;
    texRectSys.transform[rectSlot].x = scaledHalfW + 40.0f;
    texRectSys.transform[rectSlot].y = scaledHalfH + 40.0f;
    texRectSys.transform[rectSlot].scaleX = renderScale;
    texRectSys.transform[rectSlot].scaleY = renderScale;
  }

  bool running = true;
  while (running) {
    SDL_Event event{};
    while (SDL_PollEvent(&event)) {
      if (event.type == SDL_EVENT_QUIT) {
        running = false;
      }
    }

    sabre::render::RenderTextureRects(gctx, window, texRectSys);
    SDL_GL_SwapWindow(window);
  }

  sabre::render::destroyTextureRect(texRectSys, rectHandle);
  sabre::core::destroyImage(imgSys, imgHandle);
  sabre::render::shutdownTextureRectRenderer();
  sabre::render::DestroyWindow(windowSystem, winId);
  sabre::core::Quit();
  return 0;
}
