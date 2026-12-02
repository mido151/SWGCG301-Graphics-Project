#pragma once
// ---------------------------------------------------------------------------------------------
// sky.hpp  (Nour - tasks 49, 50, 51, 52: the night sky of Crystal Collector)
//
// The sky is a big sphere with a night-sky picture on its inside.
//  49  Mesh: mesh_utils::sphere(), texture: from the scene file ("night_sky").
//  50  It FOLLOWS THE CAMERA: the sphere is moved to the camera position every frame, so you
//      can never walk out of it or get closer to the stars.
//  51  It is drawn AT THE FAR PLANE: the vertex shader writes gl_Position.z = w, so after the
//      divide by w the depth is exactly 1.0 (the farthest possible). Anything else drawn on
//      that pixel is closer, so the sky is always behind everything.
//  52  Pipeline state for that to work:
//        depth test ON with GL_LEQUAL  (depth 1.0 must pass against the cleared 1.0)
//        depth write OFF               (the sky must never hide anything)
//        cull FRONT faces              (we are INSIDE the sphere, so we see its back faces)
//
// How Rahma's forward renderer (task 45) uses it: draw opaque objects, then sky.draw(...),
// then the transparent objects. Drawing the sky after the opaque objects saves work because
// covered pixels fail the depth test.
//
// Scene file (inside Mohamed's renderer config, task 69):
//   "sky": { "texture": "night_sky", "sampler": "sky", "tint": [1, 1, 1, 1] }
// ---------------------------------------------------------------------------------------------

#include <memory>
#include <string>

#include <glm/glm.hpp>
#include <nlohmann/json.hpp>

namespace our {

    class ShaderProgram; class Mesh; class Texture2D; class Sampler;

    class SkyRenderer {
        std::unique_ptr<ShaderProgram> shader;   // owned: sky.vert + sky.frag
        std::unique_ptr<Mesh> sphereMesh;        // owned: generated sphere
        Texture2D* texture = nullptr;            // NOT owned: comes from AssetLoader<Texture2D>
        Sampler* sampler = nullptr;              // NOT owned (may be null -> texture defaults)
        glm::vec4 tint = {1, 1, 1, 1};

    public:
        // Reads the "sky" object. The texture/sampler names must already be loaded as assets.
        explicit SkyRenderer(const nlohmann::json& data);
        ~SkyRenderer();

        SkyRenderer(const SkyRenderer&) = delete;
        SkyRenderer& operator=(const SkyRenderer&) = delete;

        // view and projection come from the camera, cameraPosition is the camera's world position.
        void draw(const glm::mat4& view, const glm::mat4& projection, const glm::vec3& cameraPosition) const;
    };
}