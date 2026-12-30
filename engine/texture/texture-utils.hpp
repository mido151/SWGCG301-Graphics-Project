#pragma once
// texture-utils.hpp  (Nour - task 21: Texture2D loader with stb_image and mipmaps)

#include <string>
#include "texture2d.hpp"

namespace our::texture_utils {

    // Loads a PNG/JPG/... file into a new RGBA8 texture. The caller owns the returned pointer
    // (the AssetLoader wraps it in a unique_ptr). Throws EngineError if the file is missing.
    Texture2D* loadImage(const std::string& filePath, bool generateMipmap = true);

    // Phase 3 (R3): a 1x1 texture of one color (0..255). Lit materials use it for a missing map.
    // The caller owns the returned pointer.
    Texture2D* solidColor(unsigned char r, unsigned char g, unsigned char b, unsigned char a = 255);
}