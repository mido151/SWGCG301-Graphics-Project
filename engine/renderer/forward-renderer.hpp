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
// Phase 3 (R2): collect() also gathers every entity with a Light component, and lit materials get
// the lights, the camera position and "ambientLight" from the "renderer" section.
// Phase 3 (H4): setVignetteStrength() lets the game darken the screen edges while it runs.
//
// Task 54 renders each scene into the reusable framebuffer and presents it with the existing
// post-process shader and fullscreen triangle. Task 57 will add configurable effect settings.
// ---------------------------------------------------------------------------------------------

#include <memory>
#include <string>
#include <vector>

#include <glm/glm.hpp>

#include "../ecs/system.hpp"

class Framebuffer;
class FullscreenTriangle;
struct GLFWwindow;

namespace our {

    class Entity; class Mesh; class Material; class CameraComponent; class SkyRenderer; class ShaderProgram;
    class LightComponent;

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
        struct PostProcessSettings {
            bool enabled = false;
            float vignetteStrength = 0.0f;
            float vignetteRadius = 0.45f;
            float vignetteSoftness = 0.35f;
            std::string fragmentShaderPath = "shaders/postprocess.frag";
        };

        std::unique_ptr<SkyRenderer> sky;          // null = no sky in this scene
        std::unique_ptr<::Framebuffer> sceneFramebuffer;
        std::unique_ptr<::FullscreenTriangle> fullscreenTriangle;
        std::unique_ptr<ShaderProgram> postprocessShader;
        std::string loadedPostprocessFragmentShader;
        PostProcessSettings postprocessSettings;
        glm::vec4 clearColor = {0.05f, 0.07f, 0.15f, 1.0f};
        bool warnedNoCamera = false;

        // Phase 3, R2: light that reaches everything, and the lights found in this frame.
        glm::vec3 ambientLight = {0.05f, 0.05f, 0.1f};
        std::vector<LightComponent*> lights;
        bool warnedTooManyLights = false;

        void sendLights(ShaderProgram& shader, const glm::vec3& cameraPosition) const;
        void drawCommand(const RenderCommand& command, const glm::mat4& viewProjection,
                         const glm::vec3& cameraPosition, ShaderProgram*& litShaderReady) const;

        std::vector<RenderCommand> opaqueCommands;        // kept between frames to avoid reallocating
        std::vector<RenderCommand> transparentCommands;

    public:
        static constexpr int MAX_LIGHTS = 16;   // must match MAX_LIGHTS in lit.frag

        ForwardRenderer();
        ~ForwardRenderer() override;

        void onSceneLoaded(Application& app, const nlohmann::json& sceneData) override;
        void update(Application& app, World& world, float deltaTime) override;
        void onSceneUnloaded(Application& app) override;

        // Renders into the reusable scene framebuffer and presents its color texture to the
        // window's default framebuffer. Returns false for invalid/minimized windows.
        bool renderToWindow(World& world, GLFWwindow* window);
        const ::Framebuffer* getSceneFramebuffer() const { return sceneFramebuffer.get(); }

        // Draws the world into whatever framebuffer is bound now. Used by renderer tests and by
        // renderToWindow() for the off-screen scene pass.
        void render(World& world, glm::ivec2 size);

        // Task 41-43, exposed for the tests: fills the two lists. Returns the camera that was
        // found (the first entity with a CameraComponent), or nullptr if there is none.
        CameraComponent* collect(World& world);
        const std::vector<LightComponent*>& getLights() const { return lights; }

        // Phase 3, H4: 0 = no dark edges, 1 = black edges. Turns post-processing on if it was off.
        // Loading a scene sets it back to the value in the scene file.
        void setVignetteStrength(float strength);
        float getVignetteStrength() const { return postprocessSettings.enabled ? postprocessSettings.vignetteStrength : 0.0f; }

        const std::vector<RenderCommand>& getOpaqueCommands() const { return opaqueCommands; }
        const std::vector<RenderCommand>& getTransparentCommands() const { return transparentCommands; }
    };
}
