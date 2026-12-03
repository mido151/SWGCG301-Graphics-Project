#pragma once
// ---------------------------------------------------------------------------------------------
// pipeline-state.hpp  (Rahma - tasks 29, 30, 31: PipelineState)
//
// OpenGL is a big state machine: face culling, depth testing, blending, color/depth masks.
// Every material carries ONE PipelineState that says exactly how its objects must be drawn,
// and setup() applies ALL of it before the object is drawn. Because every field is applied
// every time, an object can never "inherit" a leftover state from the object drawn before it.
//
//   faceCulling   which triangles to skip (back faces of a closed model are never visible)
//   depthTesting  hide what is behind something already drawn
//   blending      mix the new color with the color already on screen (transparency)
//   colorMask     which of R, G, B, A may be written
//   depthMask     whether the depth buffer is written (transparent objects usually: false)
//
// Scene file (inside a material, every field is optional; a missing one keeps the default below):
// "pipelineState": {
//     "faceCulling":  { "enabled": true, "culledFace": "GL_BACK", "frontFace": "GL_CCW" },
//     "depthTesting": { "enabled": true, "function": "GL_LEQUAL" },
//     "blending": { "enabled": true, "equation": "GL_FUNC_ADD",
//                   "sourceFactor": "GL_SRC_ALPHA", "destinationFactor": "GL_ONE_MINUS_SRC_ALPHA",
//                   "constantColor": [0, 0, 0, 0] },
//     "colorMask": [true, true, true, true],
//     "depthMask": true
// }
// ---------------------------------------------------------------------------------------------

#include <string>

#include <glad/gl.h>
#include <glm/glm.hpp>
#include <nlohmann/json.hpp>

namespace our {

    // Task 29: the state itself. The defaults are the OpenGL defaults.
    struct PipelineState {
        struct {
            bool enabled = false;
            GLenum culledFace = GL_BACK;   // GL_BACK, GL_FRONT or GL_FRONT_AND_BACK
            GLenum frontFace = GL_CCW;     // which winding counts as "front": GL_CCW or GL_CW
        } faceCulling;

        struct {
            bool enabled = false;
            GLenum function = GL_LEQUAL;   // pass if new depth <= stored depth (GL_LESS, GL_ALWAYS, ...)
        } depthTesting;

        struct {
            bool enabled = false;
            GLenum equation = GL_FUNC_ADD;                       // result = src*srcFactor + dst*dstFactor
            GLenum sourceFactor = GL_SRC_ALPHA;
            GLenum destinationFactor = GL_ONE_MINUS_SRC_ALPHA;
            glm::vec4 constantColor = {0, 0, 0, 0};              // used by GL_CONSTANT_COLOR / _ALPHA factors
        } blending;

        glm::bvec4 colorMask = {true, true, true, true};
        bool depthMask = true;

        // Task 30: applies the whole state to OpenGL. Call it right before drawing.
        void setup() const;

        // Task 31: reads the "pipelineState" object. Missing fields keep their current value.
        // `context` names the owner in error messages, e.g. "material 'glass'".
        void deserialize(const nlohmann::json& data, const std::string& context = "pipelineState");
    };

    // Turns "GL_BACK" into GL_BACK for every name a pipeline state can use. Throws a clear
    // error listing the allowed names when the name is wrong. `field` is used in that message.
    GLenum parseGLEnum(const nlohmann::json& value, const std::string& field, const std::string& context);
}
