#include "sabre/render/window.h"
#include "sabre/render/init.h"
#include "sabre/render/texture.h"
#include <GL/glew.h>
#include <SDL3/SDL.h>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <limits>

namespace sabre::render {

uint32_t WindowSystemData::GetWindowIndexBySdlId(uint32_t sdl_id) {
  for (size_t i = 0; i < window_pool.size(); ++i) {
    if (sdl_id == window_pool[i].sdl_id) {
      return static_cast<uint32_t>(i);
    }
  }
  return kInvalidWindowID;
}

WindowID CreateWindow(WindowSystemData &window_system, const char *title,
                      uint32_t a_width, uint32_t a_height,
                      uint64_t custom_flags) {
  // NOTE: Request OpenGL 4.1 Core Profile before creating the SDL3
  // window/context on macOS 11.
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 1);
#ifdef __APPLE__
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS,
                      SDL_GL_CONTEXT_FORWARD_COMPATIBLE_FLAG);
#endif
  SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);

  Window win{};
  win.width = a_width;
  win.height = a_height;
  SDL_strlcpy(win.title, title ? title : "", sizeof(win.title));

  const uint64_t finalFlags = custom_flags | SDL_WINDOW_OPENGL;
  win.handle = SDL_CreateWindow(win.title, static_cast<int>(win.width),
                                static_cast<int>(win.height), finalFlags);
  if (win.handle == nullptr) {
    SDL_Log("Failed to create window: %s", SDL_GetError());
    return kInvalidWindowID;
  }

  win.gl_context = SDL_GL_CreateContext(win.handle);
  if (win.gl_context == nullptr) {
    std::cerr << "SDL_GL_CreateContext failed: " << SDL_GetError() << "\n";
    SDL_DestroyWindow(win.handle);
    return kInvalidWindowID;
  }

  SDL_GL_MakeCurrent(win.handle, win.gl_context);
  SDL_GL_SetSwapInterval(1);

  glewExperimental = GL_TRUE;
  const GLenum glewStatus = glewInit();
  if (glewStatus != GLEW_OK) {
    std::cerr << "glewInit failed: " << glewGetErrorString(glewStatus) << "\n";
    SDL_GL_DestroyContext(win.gl_context);
    SDL_DestroyWindow(win.handle);
    return kInvalidWindowID;
  }
  glGetError(); // NOTE: Clear harmless GL_INVALID_ENUM set by glewExperimental.

  // NOTE: Log active OpenGL and GLSL versions to verify Core Profile
  // activation.
  const GLubyte *glVersion = glGetString(GL_VERSION);
  const GLubyte *glslVersion = glGetString(GL_SHADING_LANGUAGE_VERSION);
  std::cout << "OpenGL Version: "
            << (glVersion ? reinterpret_cast<const char *>(glVersion)
                          : "unknown")
            << "\n";
  std::cout << "GLSL Version: "
            << (glslVersion ? reinterpret_cast<const char *>(glslVersion)
                            : "unknown")
            << "\n";

  win.sdl_id = SDL_GetWindowID(win.handle);
  const WindowID newId =
      static_cast<WindowID>(window_system.window_pool.size());
  window_system.window_pool.push_back(win);
  return newId;
}

void DestroyWindow(WindowSystemData &window_system, WindowID win_idx) {
  if (win_idx >= window_system.window_pool.size()) {
    return;
  }

  Window &win = window_system.window_pool[win_idx];

  if (win.gl_context != nullptr) {
    SDL_GL_DestroyContext(win.gl_context);
    win.gl_context = nullptr;
  }

  if (win.handle != nullptr) {
    SDL_DestroyWindow(win.handle);
    win.handle = nullptr;
  }

  if (win_idx < window_system.window_pool.size() - 1) {
    window_system.window_pool[win_idx] = window_system.window_pool.back();
  }

  window_system.window_pool.pop_back();
}

} // namespace sabre::render
