#include "sabre/core/core.h"
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

namespace sabre::core {

std::string loadFile(GlobalContext gctx, const std::string &path) {
  std::filesystem::path p(gctx.project_dir + path);
  auto size = std::filesystem::file_size(p);
  std::string content(size, '\0');
  std::ifstream file(p, std::ios::binary);
  file.read(content.data(), size);
  return content;
}

void saveFile(GlobalContext gctx, const std::string path,
              const std::string &file, bool append) {
  std::filesystem::path p(gctx.project_dir + path);

  // Choose the mode inline so outFile stays in the function's scope
  std::ofstream outFile(p, append ? std::ios::app : std::ios::trunc);

  if (!outFile) {
    std::cout << "File could not be opened at: " << p.filename() << std::endl;
    return;
  }

  outFile << file;
  outFile.close();
}

void ensureDefaultShaders(GlobalContext gctx) {
  saveFile(gctx, "shaders/texturerect.vert",
           "#version 330 corelayout (location = 0) in vec2 aPos;layout "
           "(location = 1) in vec2 aTexCoord;out vec2 vTexCoord;\n\nuniform "
           "mat4 projection;\nuniform mat4 model;\n\nvoid main() {\n    "
           "gl_Position = projection * model * vec4(aPos, 0.0, 1.0);\n    "
           "vTexCoord = aTexCoord;\n}\n",
           false);
  saveFile(gctx, "shaders/texturerect.frag",
           "#version 150 core\n"
           "in vec2 vTexCoord;\n"
           "out vec4 fragColor;\n"
           "uniform sampler2D uTexture;\n"
           "\n"
           "void main() \n{"
           "  fragColor = texture(uTexture, vTexCoord);\n"
           "}\n",
           false);
  log::info("Wrote shader info to shader files in res://shaders");
}

} // namespace sabre::core

namespace sabre::log {

void error(std::string message) {
  std::cerr << "[ERROR] - " << message << std::endl;
}
void error(std::string message, int code) {
  std::cerr << "[ERROR] - " << message << "\n         Error code: " << code
            << std::endl;
}

void warn(std::string message) {
  std::cout << "[WARN] - " << message << std::endl;
}

void info(std::string message) {
  std::cout << "[INFO] - " << message << std::endl;
}

} // namespace sabre::log
