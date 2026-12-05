#pragma once
// vertex.hpp  (Nour - task 23)
// The layout of one vertex on the GPU. The attribute locations below must match the
// "layout(location = N)" lines in every vertex shader.

#include <glm/glm.hpp>

namespace our {

    // Attribute locations shared by all shaders.
    namespace attrib {
        constexpr unsigned POSITION  = 0;
        constexpr unsigned COLOR     = 1;
        constexpr unsigned TEX_COORD = 2;
        constexpr unsigned NORMAL    = 3;   // not used in Phase 2; ready for lighting in Phase 3
        constexpr unsigned TANGENT   = 4;   // xyz direction, w = tangent-frame handedness (0 = unavailable)
    }

    struct Vertex {
        glm::vec3  position;
        glm::u8vec4 color = {255, 255, 255, 255};   // 4 bytes, read as 0..1 floats in the shader
        glm::vec2  texCoord;
        glm::vec3  normal;
        glm::vec4  tangent = {0.0f, 0.0f, 0.0f, 0.0f};
    };
}
