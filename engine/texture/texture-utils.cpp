#include "texture-utils.hpp"

#include <filesystem>

#include "../common/errors.hpp"

// stb_image's function bodies are compiled once in Hesham's vendor/stb/stb_image.cpp
// (it defines STB_IMAGE_IMPLEMENTATION), so here we only include the declarations.
#include <stb_image.h>

namespace our::texture_utils {

    Texture2D* loadImage(const std::string& filePath, bool generateMipmap) {
        // Image files store the top row first, but OpenGL expects the bottom row first
        // (texture coordinate v = 0 is the bottom). Flip while loading.
        stbi_set_flip_vertically_on_load(true);

        if (!std::filesystem::exists(filePath)) {
            fail("Missing texture file: '" + filePath + "'.\n  Working directory is: " +
                 std::filesystem::current_path().string() +
                 "\n  Check the path in the scene file (it is relative to the exe folder).");
        }

        int width = 0, height = 0, channelsInFile = 0;
        // Ask for 4 channels (RGBA) always, so every texture has the same layout.
        unsigned char* pixels = stbi_load(filePath.c_str(), &width, &height, &channelsInFile, 4);
        if (!pixels) {
            fail("Could not read texture '" + filePath + "': " + stbi_failure_reason() +
                 " (is it really a PNG/JPG image?)");
        }

        auto* texture = new Texture2D();
        texture->bind();
        // RGBA8 rows are always 4-byte aligned, so the default unpack alignment (4) is fine.
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
        if (generateMipmap) {
            // Mipmaps = smaller copies of the image (1/2, 1/4, ...). Used when the texture is far
            // away, which removes shimmering. Needed for the *_MIPMAP_* min filters.
            glGenerateMipmap(GL_TEXTURE_2D);
        }
        Texture2D::unbind();

        stbi_image_free(pixels);   // the GPU has its own copy now
        return texture;
    }

    Texture2D* solidColor(unsigned char r, unsigned char g, unsigned char b, unsigned char a) {
        const unsigned char pixel[4] = {r, g, b, a};
        auto* texture = new Texture2D();
        texture->bind();
        // A 1x1 image already has every mipmap level, so it works with any sampler filter.
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        Texture2D::unbind();
        return texture;
    }
}
