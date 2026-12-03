#pragma once
// ---------------------------------------------------------------------------------------------
// forward-renderer.hpp  (Rahma - tasks 41 to 48: the forward renderer)
//
// The system that draws the world every frame. It must be the LAST system added in main.cpp.
//
// One frame:
//   41  loop over the entities: find the camera and every entity with a Mesh Renderer
//   42  for each drawable, compute its distance from the camera ALONG THE VIEW DIRECTION
//   43  split them in two lists: opaque materials and transparent materials
//   44  sort the opaque list NEAR -> FAR (objects in front fill the depth buffer first, so
//       pixels hidden behind them fail the depth test and their fragment shader is skipped)
//   48  clear color + depth (turning the color/depth masks back on first, see below)
//   45  draw in this order:
//         1. opaque objects
//         2. the sky (at the far plane, only where nothing opaque was drawn)
//         3. transparent objects FAR -> NEAR, so each one blends over what is behind it
//   46  per object: material->setup(), "transform" = projection * view * model, mesh->draw()
//   47  no camera -> just clear the screen and warn once (no crash);
//       window resized -> the aspect ratio comes from the framebuffer size every frame
//
// Scene file ("renderer" section, all optional):
//   "renderer": {
//       "clearColor": [0.05, 0.07, 0.15, 1],
//       "sky": { "texture": "night_sky", "sampler": "sky", "tint": [1, 1, 1, 1] }   <- Nour's SkyRenderer
//   }
// Post-processing ("postprocess", Hesham tasks 54-57 + Mohamed task 69) plugs in at the
// marked spot in update(): render the scene into Hesham's framebuffer instead of the screen.
// ---------------------------------------------------------------------------------------------

#include <memory>
#include <vector>

#include <glm/glm.hpp>

#include "../ecs/system.hpp"

namespace our {

    class Entity; class Mesh; class Material; class CameraComponent; class SkyRenderer;

    // Everything needed to draw one object, collected once per frame.
    struct RenderCommand {
        glm::mat4 localToWorld;    // model matrix
        glm::vec3 center;          // world position of the object's origin
        float depth = 0.0f;        // task 42: distance from the camera along its view direction
        Mesh* mesh = nullptr;
        Material* material = nullptr;
    };

    // Task 42: signed distance of `point` in front of the camera, measured along the camera's
    // forward direction (not the straight-line distance). This is what the depth buffer
    // compares, so sorting by it matches what is really in front on screen.
    float depthAlongView(const glm::vec3& point, const glm::vec3& cameraPosition, const glm::vec3& cameraForward);

    // Task 44: opaque, near -> far.   Task 45: transparent, far -> near.
    // std::stable_sort: two objects at the same depth keep their order from the scene file,
    // so they never flicker by swapping places from one frame to the next.
    void sortOpaque(std::vector<RenderCommand>& commands);
    void sortTransparent(std::vector<RenderCommand>& commands);

    class ForwardRenderer : public System {
        std::unique_ptr<SkyRenderer> sky;          // null = no sky in this scene
        glm::vec4 clearColor = {0.05f, 0.07f, 0.15f, 1.0f};
        bool warnedNoCamera = false;

        std::vector<RenderCommand> opaqueCommands;        // kept between frames to avoid reallocating
        std::vector<RenderCommand> transparentCommands;

    public:
        ForwardRenderer();
        ~ForwardRenderer() override;

        void onSceneLoaded(Application& app, const nlohmann::json& sceneData) override;
        void update(Application& app, World& world, float deltaTime) override;
        void onSceneUnloaded(Application& app) override;

        // Draws the world into whatever framebuffer is bound now (the screen, or later Hesham's
        // post-processing framebuffer). size = framebuffer size in pixels. update() calls it.
        void render(World& world, glm::ivec2 size);

        // Task 41-43, exposed for the tests: fills the two lists. Returns the camera that was
        // found (the first entity with a CameraComponent), or nullptr if there is none.
        CameraComponent* collect(World& world);
        const std::vector<RenderCommand>& getOpaqueCommands() const { return opaqueCommands; }
        const std::vector<RenderCommand>& getTransparentCommands() const { return transparentCommands; }
    };
}
