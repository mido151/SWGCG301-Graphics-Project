#pragma once
// texture-utils.hpp  (Nour - task 21: Texture2D loader with stb_image and mipmaps)

#include <string>
#include "texture2d.hpp"

namespace our::texture_utils {

    // Loads a PNG/JPG/... file into a new RGBA8 texture. The caller owns the returned pointer
    // (the AssetLoader wraps it in a unique_ptr). Throws EngineError if the file is missing.
    Texture2D* loadImage(const std::string& filePath, bool generateMipmap = true);
}