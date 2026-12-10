#include "sabre/render/texture.h"
#include "sabre/core/core.h"
#include <algorithm>
#include <cstdint>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <imgui.h>
#include <iostream>
#include <string>
#include <utility>
#include <vector>

namespace sabre::render {
namespace {

constexpr const char *kDefaultVertShaderPath = "shaders/texturerect.vert";
constexpr const char *kDefaultFragShaderPath = "shaders/texturerect.frag";

// NOTE: Static centered unit quad (-0.5 to 0.5) with top-left (0,0) UVs.
constexpr float kUnitQuadVertices[6 * 4] = {
    -0.5f, -0.5f, 0.0f, 0.0f, 0.5f, -0.5f, 1.0f, 0.0f, 0.5f,  0.5f, 1.0f, 1.0f,

    -0.5f, -0.5f, 0.0f, 0.0f, 0.5f, 0.5f,  1.0f, 1.0f, -0.5f, 0.5f, 0.0f, 1.0f};

struct CoreQuadRenderer {
  bool initialized = false;
  GLuint shaderProgram = 0;
  GLuint vao = 0;
  GLuint vbo = 0;
  GLint textureUniformLoc = -1;
  GLint projectionUniformLoc = -1;
  GLint modelUniformLoc = -1;
};

CoreQuadRenderer gQuadRenderer{};

GLenum toGlFilterMode(sabre::core::TextureFilterMode mode) {
  switch (mode) {
  case sabre::core::TextureFilterMode::LINEAR:
  case sabre::core::TextureFilterMode::BILINEAR:
    return GL_LINEAR;
  case sabre::core::TextureFilterMode::NEAREST:
  default:
    return GL_NEAREST;
  }
}

GLuint compileShaderFromFile(const sabre::core::GlobalContext &gctx,
                             GLenum shaderType, const char *shaderPath) {
  const std::string sourceStr = core::loadFile(gctx, shaderPath);
  if (sourceStr.empty()) {
    std::cerr << "Failed to load shader file via LoadFile: " << shaderPath
              << "\n";
    return 0;
  }

  const char *sourcePtr = sourceStr.c_str();
  const GLuint shaderId = glCreateShader(shaderType);
  glShaderSource(shaderId, 1, &sourcePtr, nullptr);
  glCompileShader(shaderId);

  GLint compiled = GL_FALSE;
  glGetShaderiv(shaderId, GL_COMPILE_STATUS, &compiled);
  if (compiled == GL_FALSE) {
    GLint logLength = 0;
    glGetShaderiv(shaderId, GL_INFO_LOG_LENGTH, &logLength);
    std::string log(static_cast<size_t>(logLength > 1 ? logLength : 1), '\0');
    glGetShaderInfoLog(shaderId, logLength, nullptr, log.data());
    std::cerr << "Shader compile failed (" << shaderPath << "): " << log
              << "\n";
    glDeleteShader(shaderId);
    return 0;
  }
  return shaderId;
}

bool ensureCoreQuadRenderer(const sabre::core::GlobalContext &gctx) {
  if (gQuadRenderer.initialized) {
    return true;
  }

  const GLuint vertShader =
      compileShaderFromFile(gctx, GL_VERTEX_SHADER, kDefaultVertShaderPath);
  if (vertShader == 0) {
    return false;
  }

  const GLuint fragShader =
      compileShaderFromFile(gctx, GL_FRAGMENT_SHADER, kDefaultFragShaderPath);
  if (fragShader == 0) {
    glDeleteShader(vertShader);
    return false;
  }

  const GLuint program = glCreateProgram();
  glAttachShader(program, vertShader);
  glAttachShader(program, fragShader);
  // NOTE: Bind attribute locations before glLinkProgram so they take effect on
  // link.
  glBindAttribLocation(program, 0, "aPos");
  glBindAttribLocation(program, 1, "aTexCoord");
  glLinkProgram(program);

  glDeleteShader(vertShader);
  glDeleteShader(fragShader);

  GLint linked = GL_FALSE;
  glGetProgramiv(program, GL_LINK_STATUS, &linked);
  if (linked == GL_FALSE) {
    GLint logLength = 0;
    glGetProgramiv(program, GL_INFO_LOG_LENGTH, &logLength);
    std::string log(static_cast<size_t>(logLength > 1 ? logLength : 1), '\0');
    glGetProgramInfoLog(program, logLength, nullptr, log.data());
    std::cerr << "Shader link failed: " << log << "\n";
    glDeleteProgram(program);
    return false;
  }

  GLuint vao = 0;
  GLuint vbo = 0;
  glGenVertexArrays(1, &vao);
  glGenBuffers(1, &vbo);

  glBindVertexArray(vao);
  glBindBuffer(GL_ARRAY_BUFFER, vbo);
  glBufferData(GL_ARRAY_BUFFER, sizeof(kUnitQuadVertices), kUnitQuadVertices,
               GL_STATIC_DRAW);

  glEnableVertexAttribArray(0);
  glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(float) * 4,
                        reinterpret_cast<const void *>(0));

  glEnableVertexAttribArray(1);
  glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(float) * 4,
                        reinterpret_cast<const void *>(sizeof(float) * 2));

  glBindBuffer(GL_ARRAY_BUFFER, 0);
  glBindVertexArray(0);

  gQuadRenderer.shaderProgram = program;
  gQuadRenderer.vao = vao;
  gQuadRenderer.vbo = vbo;
  gQuadRenderer.textureUniformLoc = glGetUniformLocation(program, "uTexture");
  gQuadRenderer.projectionUniformLoc =
      glGetUniformLocation(program, "projection");
  gQuadRenderer.modelUniformLoc = glGetUniformLocation(program, "model");
  gQuadRenderer.initialized = true;
  return true;
}

void initializeTextureObject(TextureRect &procTex, uint32_t width,
                             uint32_t height,
                             sabre::core::TextureFilterMode filterMode) {
  procTex.width = width;
  procTex.height = height;
  procTex.filterMode = filterMode;
  procTex.textureBuffer.assign(static_cast<size_t>(width) * height,
                               0xFF000000u);
  procTex.isDirty = true;

  if (procTex.glTextureId == 0) {
    glGenTextures(1, &procTex.glTextureId);
  }

  const GLenum glFilter = toGlFilterMode(filterMode);

  glBindTexture(GL_TEXTURE_2D, procTex.glTextureId);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, glFilter);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, glFilter);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, static_cast<GLsizei>(width),
               static_cast<GLsizei>(height), 0, GL_RGBA, GL_UNSIGNED_BYTE,
               procTex.textureBuffer.data());
  glBindTexture(GL_TEXTURE_2D, 0);
}

} // namespace

uint32_t CreateTextureRect(sabre::core::GlobalContext &gctx,
                           TextureRectSystem &sys, uint32_t width,
                           uint32_t height) {
  const uint32_t handle = core::getFreeHandle<TextureRectSystem>(sys);
  if (handle == kInvalidHandle) {
    return kInvalidHandle;
  }

  const uint32_t slot = core::getSlot<TextureRectSystem>(sys, handle);
  TextureRect procTex;
  initializeTextureObject(procTex, width, height, gctx.defaultFilterMode);

  const size_t slotSize = static_cast<size_t>(slot) + 1;
  if (sys.transform.size() < slotSize) {
    sys.transform.resize(slotSize);
    sys.width.resize(slotSize);
    sys.height.resize(slotSize);
    sys.filterMode.resize(slotSize);
    sys.isDirty.resize(slotSize);
    sys.buffers.resize(slotSize);
    sys.glTextureId.resize(slotSize);
    sys.isRendered.resize(slotSize);
  }

  // NOTE: Ensure non-zero default scale if Transform defaults to zero.
  core::Transform defaultTransform{};
  if (defaultTransform.scaleX == 0.0f) {
    defaultTransform.scaleX = 1.0f;
  }
  if (defaultTransform.scaleY == 0.0f) {
    defaultTransform.scaleY = 1.0f;
  }

  sys.transform[slot] = defaultTransform;
  sys.width[slot] = procTex.width;
  sys.height[slot] = procTex.height;
  sys.filterMode[slot] = procTex.filterMode;
  sys.isDirty[slot] = procTex.isDirty;
  sys.buffers[slot].buffer = std::move(procTex.textureBuffer);
  sys.glTextureId[slot] = procTex.glTextureId;
  sys.isRendered[slot] = true;
  return handle;
}

void setTextureBuffer(TextureRectSystem &sys, std::vector<uint32_t> buffer,
                      uint32_t id) {
  const uint32_t idx = core::getSlot<TextureRectSystem>(sys, id);
  if (idx == kInvalidSlot || idx >= sys.buffers.size() ||
      idx >= sys.isDirty.size()) {
    sabre::log::error("setTextureBuffer: Invalid texture handle");
    return;
  }

  if (buffer.size() == sys.buffers[idx].buffer.size()) {
    std::copy(buffer.begin(), buffer.end(), sys.buffers[idx].buffer.begin());
    sys.isDirty[idx] = true;
    uploadTextureBuffer(sys, id);
  } else {
    std::cerr << "Buffer of incorrect size provided to setTextureBuffer. "
                 "Original buffer size: "
              << sys.buffers[idx].buffer.size()
              << "B, provided buffer size: " << buffer.size() << std::endl;
  }
}

void uploadTextureBuffer(TextureRectSystem &sys, uint32_t id) {
  const uint32_t slot = core::getSlot<TextureRectSystem>(sys, id);
  if (slot == kInvalidSlot || slot >= sys.isDirty.size() ||
      slot >= sys.glTextureId.size() || slot >= sys.buffers.size() ||
      slot >= sys.width.size() || slot >= sys.height.size()) {
    sabre::log::error("uploadTextureBuffer: Invalid texture handle");
    return;
  }

  if (!sys.isDirty[slot] || sys.glTextureId[slot] == 0 ||
      sys.buffers[slot].buffer.empty()) {
    return;
  }

  glBindTexture(GL_TEXTURE_2D, sys.glTextureId[slot]);
  glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, static_cast<GLsizei>(sys.width[slot]),
                  static_cast<GLsizei>(sys.height[slot]), GL_RGBA,
                  GL_UNSIGNED_BYTE, sys.buffers[slot].buffer.data());
  glBindTexture(GL_TEXTURE_2D, 0);
  sys.isDirty[slot] = false;
}

void RenderTextureRect(const sabre::core::GlobalContext &gctx,
                       SDL_Window *window, TextureRectSystem &sys,
                       uint32_t id) {
  const uint32_t slot = core::getSlot<TextureRectSystem>(sys, id);
  if (slot == kInvalidSlot || slot >= sys.width.size() ||
      slot >= sys.height.size() || slot >= sys.glTextureId.size() ||
      slot >= sys.transform.size()) {
    sabre::log::error("RenderTextureRect: Invalid texture handle");
    return;
  }

  if (!window || sys.width[slot] == 0 || sys.height[slot] == 0 ||
      sys.glTextureId[slot] == 0) {
    return;
  }

  int pixelW = 0;
  int pixelH = 0;
  SDL_GetWindowSizeInPixels(window, &pixelW, &pixelH);
  if (pixelW <= 0 || pixelH <= 0) {
    return;
  }

  if (!ensureCoreQuadRenderer(gctx)) {
    return;
  }

  uploadTextureBuffer(sys, id);

  const float screenWidth = static_cast<float>(pixelW);
  const float screenHeight = static_cast<float>(pixelH);
  const core::Transform &t = sys.transform[slot];
  const float scaleX = (t.scaleX == 0.0f) ? 1.0f : t.scaleX;
  const float scaleY = (t.scaleY == 0.0f) ? 1.0f : t.scaleY;

  glViewport(0, 0, pixelW, pixelH);
  glUseProgram(gQuadRenderer.shaderProgram);

  const glm::mat4 projection =
      glm::ortho(0.0f, screenWidth, screenHeight, 0.0f, -1.0f, 1.0f);

  glm::mat4 model = glm::mat4(1.0f);
  model = glm::translate(model, glm::vec3(t.x, t.y, t.z));
  model = glm::rotate(model, glm::radians(t.rot), glm::vec3(0.0f, 0.0f, 1.0f));
  model = glm::scale(
      model, glm::vec3(static_cast<float>(sys.width[slot]) * scaleX,
                       static_cast<float>(sys.height[slot]) * scaleY, 1.0f));

  if (gQuadRenderer.projectionUniformLoc >= 0) {
    glUniformMatrix4fv(gQuadRenderer.projectionUniformLoc, 1, GL_FALSE,
                       glm::value_ptr(projection));
  }
  if (gQuadRenderer.modelUniformLoc >= 0) {
    glUniformMatrix4fv(gQuadRenderer.modelUniformLoc, 1, GL_FALSE,
                       glm::value_ptr(model));
  }

  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, sys.glTextureId[slot]);
  if (gQuadRenderer.textureUniformLoc >= 0) {
    glUniform1i(gQuadRenderer.textureUniformLoc, 0);
  }

  glBindVertexArray(gQuadRenderer.vao);
  glDrawArrays(GL_TRIANGLES, 0, 6);
  glBindVertexArray(0);

  glBindTexture(GL_TEXTURE_2D, 0);
  glUseProgram(0);
}

void shutdownTextureRectRenderer() {
  if (gQuadRenderer.vbo != 0) {
    glDeleteBuffers(1, &gQuadRenderer.vbo);
    gQuadRenderer.vbo = 0;
  }
  if (gQuadRenderer.vao != 0) {
    glDeleteVertexArrays(1, &gQuadRenderer.vao);
    gQuadRenderer.vao = 0;
  }
  if (gQuadRenderer.shaderProgram != 0) {
    glDeleteProgram(gQuadRenderer.shaderProgram);
    gQuadRenderer.shaderProgram = 0;
  }
  gQuadRenderer.textureUniformLoc = -1;
  gQuadRenderer.projectionUniformLoc = -1;
  gQuadRenderer.modelUniformLoc = -1;
  gQuadRenderer.initialized = false;
}

void destroyTextureRect(TextureRectSystem &sys, uint32_t id) {
  const uint32_t slot = core::getSlot<TextureRectSystem>(sys, id);
  if (slot == kInvalidSlot) {
    sabre::log::error("destroyProcTextureObject: Invalid texture handle");
    return;
  }

  if (slot < sys.glTextureId.size() && sys.glTextureId[slot] != 0) {
    glDeleteTextures(1, &sys.glTextureId[slot]);
    sys.glTextureId[slot] = 0;
  }

  if (slot < sys.buffers.size()) {
    sys.buffers[slot].buffer.clear();
  }
  if (slot < sys.width.size()) {
    sys.width[slot] = 0;
  }
  if (slot < sys.height.size()) {
    sys.height[slot] = 0;
  }
  if (slot < sys.isDirty.size()) {
    sys.isDirty[slot] = false;
  }
  if (slot < sys.isRendered.size()) {
    sys.isRendered[slot] = false;
  }
  if (slot < sys.transform.size()) {
    sys.transform[slot] = core::Transform{};
  }

  core::releaseHandle<TextureRectSystem>(sys, id);
}

void RenderTextureRects(const sabre::core::GlobalContext &gctx,
                        SDL_Window *window, TextureRectSystem &sys) {
  if (!window || sys.slotToHandle.empty()) {
    return;
  }

  int pixelW = 0;
  int pixelH = 0;
  SDL_GetWindowSizeInPixels(window, &pixelW, &pixelH);
  if (pixelW <= 0 || pixelH <= 0) {
    return;
  }

  if (!ensureCoreQuadRenderer(gctx)) {
    return;
  }

  const float screenWidth = static_cast<float>(pixelW);
  const float screenHeight = static_cast<float>(pixelH);

  glViewport(0, 0, pixelW, pixelH);

  glClearColor(0.05f, 0.05f, 0.08f, 1.0f);
  glClear(GL_COLOR_BUFFER_BIT);
  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

  glUseProgram(gQuadRenderer.shaderProgram);

  const glm::mat4 projection =
      glm::ortho(0.0f, screenWidth, screenHeight, 0.0f, -1.0f, 1.0f);
  if (gQuadRenderer.projectionUniformLoc >= 0) {
    glUniformMatrix4fv(gQuadRenderer.projectionUniformLoc, 1, GL_FALSE,
                       glm::value_ptr(projection));
  }

  glActiveTexture(GL_TEXTURE0);
  if (gQuadRenderer.textureUniformLoc >= 0) {
    glUniform1i(gQuadRenderer.textureUniformLoc, 0);
  }

  glBindVertexArray(gQuadRenderer.vao);

  GLuint boundTexture = 0;
  const uint32_t slotCount = static_cast<uint32_t>(sys.slotToHandle.size());

  for (uint32_t slot = 0; slot < slotCount; ++slot) {
    const uint32_t handle = sys.slotToHandle[slot];

    if (handle == kInvalidHandle || slot >= sys.isRendered.size() ||
        !sys.isRendered[slot] || sys.width[slot] == 0 ||
        sys.height[slot] == 0 || sys.glTextureId[slot] == 0) {
      continue;
    }

    // NOTE: uploadTextureBuffer unbinds GL_TEXTURE_2D, so reset boundTexture to
    // force rebind.
    if (sys.isDirty[slot]) {
      uploadTextureBuffer(sys, handle);
      boundTexture = 0;
    }

    const core::Transform &t = sys.transform[slot];
    const float scaleX = (t.scaleX == 0.0f) ? 1.0f : t.scaleX;
    const float scaleY = (t.scaleY == 0.0f) ? 1.0f : t.scaleY;

    glm::mat4 model = glm::mat4(1.0f);
    model = glm::translate(model, glm::vec3(t.x, t.y, t.z));
    model =
        glm::rotate(model, glm::radians(t.rot), glm::vec3(0.0f, 0.0f, 1.0f));
    model = glm::scale(
        model, glm::vec3(static_cast<float>(sys.width[slot]) * scaleX,
                         static_cast<float>(sys.height[slot]) * scaleY, 1.0f));

    if (gQuadRenderer.modelUniformLoc >= 0) {
      glUniformMatrix4fv(gQuadRenderer.modelUniformLoc, 1, GL_FALSE,
                         glm::value_ptr(model));
    }

    if (boundTexture != sys.glTextureId[slot]) {
      boundTexture = sys.glTextureId[slot];
      glBindTexture(GL_TEXTURE_2D, boundTexture);
    }

    glDrawArrays(GL_TRIANGLES, 0, 6);
  }

  glBindVertexArray(0);
  glBindTexture(GL_TEXTURE_2D, 0);
  glUseProgram(0);
}

} // namespace sabre::render
