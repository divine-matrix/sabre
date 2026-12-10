#include "sabre/core/core.h"
#include <SDL3/SDL_init.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

namespace sabre::core {

bool Init(GlobalContext &gctx) {
  const SDL_InitFlags initFlags = gctx.sdl_flags | SDL_INIT_VIDEO;
  gctx.sdl_flags = initFlags;

  if (!SDL_Init(gctx.sdl_flags)) {
    std::cout << "[engine - init] [error] - Failed to initialise SDL"
              << std::endl;
    std::cerr << "Failed to initialise SDL";
    return false;
  }

  // NOTE: Verify SDL3 GL attribute calls succeed before creating
  // window/context.
  if (!SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK,
                           SDL_GL_CONTEXT_PROFILE_CORE) ||
      !SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4) ||
      !SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 1)) {
    std::cerr << "SDL_GL_SetAttribute failed: " << SDL_GetError() << "\n";
  }
#ifdef __APPLE__
  if (!SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS,
                           SDL_GL_CONTEXT_FORWARD_COMPATIBLE_FLAG)) {
    std::cerr << "SDL_GL_SetAttribute forward-compatible failed: "
              << SDL_GetError() << "\n";
  }
#endif
  return true;
}

void Quit() { SDL_Quit(); }

} // namespace sabre::core
