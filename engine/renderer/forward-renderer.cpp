#include "forward-renderer.hpp"

#include <algorithm>

#include <glad/gl.h>

#include "../app/application.hpp"
#include "../common/errors.hpp"
#include "../components/camera.hpp"
#include "../components/mesh-renderer.hpp"
#include "../ecs/entity.hpp"
#include "../ecs/world.hpp"
#include "../material/material.hpp"
#include "../mesh/mesh.hpp"
#include "../shader/shader.hpp"
#include "../sky/sky.hpp"

namespace our {

    ForwardRenderer::ForwardRenderer() = default;
    ForwardRenderer::~ForwardRenderer() = default;   // here, where SkyRenderer is a complete type

    // ---------------------------------------------------------------- scene load / unload

    void ForwardRenderer::onSceneLoaded(Application& app, const nlohmann::json& sceneData) {
        (void)app;
        warnedNoCamera = false;
        sky.reset();
        clearColor = {0.05f, 0.07f, 0.15f, 1.0f};
        if (!sceneData.contains("renderer")) return;

        const auto& config = sceneData["renderer"];
        if (config.contains("clearColor")) {
            const auto& c = config["clearColor"];
            if (!c.is_array() || c.size() != 4) fail("\"clearColor\" in \"renderer\" must be 4 numbers, like [0, 0, 0, 1]. Got: " + c.dump());
            clearColor = {c[0].get<float>(), c[1].get<float>(), c[2].get<float>(), c[3].get<float>()};
        }
        if (config.contains("sky")) sky = std::make_unique<SkyRenderer>(config["sky"]);   // Nour (tasks 49-52)
    }

    void ForwardRenderer::onSceneUnloaded(Application& app) {
        (void)app;
        // Every pointer below points into the world or the assets, which are about to be deleted.
        opaqueCommands.clear();
        transparentCommands.clear();
        sky.reset();   // frees the sky's own shader and sphere before the context goes away
    }

    // ---------------------------------------------------------------- tasks 42, 44

    float depthAlongView(const glm::vec3& point, const glm::vec3& cameraPosition, const glm::vec3& cameraForward) {
        return glm::dot(point - cameraPosition, cameraForward);
    }

    void sortOpaque(std::vector<RenderCommand>& commands) {
        std::stable_sort(commands.begin(), commands.end(),
                         [](const RenderCommand& a, const RenderCommand& b) { return a.depth < b.depth; });
    }

    void sortTransparent(std::vector<RenderCommand>& commands) {
        std::stable_sort(commands.begin(), commands.end(),
                         [](const RenderCommand& a, const RenderCommand& b) { return a.depth > b.depth; });
    }

    // ---------------------------------------------------------------- tasks 41, 42, 43

    CameraComponent* ForwardRenderer::collect(World& world) {
        opaqueCommands.clear();
        transparentCommands.clear();
        CameraComponent* camera = nullptr;

        // Task 41: one loop over the entities finds the camera and every drawable.
        for (const auto& entity : world.getEntities()) {
            if (world.isMarkedForRemoval(entity.get())) continue;   // deleted at the end of this frame
            if (!camera) camera = entity->getComponent<CameraComponent>();

            auto* renderer = entity->getComponent<MeshRendererComponent>();
            if (!renderer || !renderer->mesh || !renderer->material) continue;

            RenderCommand command;
            command.localToWorld = entity->getLocalToWorldMatrix();
            command.center = glm::vec3(command.localToWorld * glm::vec4(0, 0, 0, 1));
            command.mesh = renderer->mesh;
            command.material = renderer->material;

            // Task 43: the material decides which pass the object belongs to.
            (renderer->material->transparent ? transparentCommands : opaqueCommands).push_back(command);
        }
        if (!camera) return nullptr;

        // Task 42: needs the camera, so it is done after the loop.
        glm::mat4 cameraWorld = camera->getOwner()->getLocalToWorldMatrix();
        glm::vec3 cameraPosition = glm::vec3(cameraWorld * glm::vec4(0, 0, 0, 1));
        glm::vec3 cameraForward = glm::normalize(glm::vec3(cameraWorld * glm::vec4(0, 0, -1, 0)));
        for (auto& c : opaqueCommands) c.depth = depthAlongView(c.center, cameraPosition, cameraForward);
        for (auto& c : transparentCommands) c.depth = depthAlongView(c.center, cameraPosition, cameraForward);

        sortOpaque(opaqueCommands);             // task 44
        sortTransparent(transparentCommands);   // task 45
        return camera;
    }

    // ---------------------------------------------------------------- tasks 45 to 48

    // Task 48: clear the screen. glClear obeys glColorMask and glDepthMask, so if the last object
    // of the previous frame turned a mask off (e.g. a transparent material with depthMask false),
    // the clear would silently do nothing. Turn both masks on first.
    static void clearScreen(const glm::vec4& color) {
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        glDepthMask(GL_TRUE);
        glClearColor(color.r, color.g, color.b, color.a);
        glClearDepth(1.0);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    }

    // Task 46: draw one object.
    static void drawCommand(const RenderCommand& command, const glm::mat4& viewProjection) {
        command.material->setup();   // pipeline state + shader + material uniforms + textures
        command.material->shader->set("transform", viewProjection * command.localToWorld);
        command.mesh->draw();
    }

    void ForwardRenderer::update(Application& app, World& world, float deltaTime) {
        (void)deltaTime;
        // Task 47: the window size can change at any time, so read it every frame.
        render(world, app.getFramebufferSize());
    }

    void ForwardRenderer::render(World& world, glm::ivec2 size) {
        if (size.x <= 0 || size.y <= 0) return;   // minimized: nothing to draw
        glViewport(0, 0, size.x, size.y);

        // HESHAM (task 54): when post-processing is on, bind the framebuffer here, and after the
        // transparent pass bind the screen again and draw the fullscreen triangle with the effect.

        CameraComponent* camera = collect(world);   // tasks 41-44

        // Task 48: clear (also the only thing we do when there is no camera).
        clearScreen(clearColor);

        // Task 47: a scene with no camera is not an error (e.g. a loading screen); just warn once.
        if (!camera) {
            if (!warnedNoCamera) {
                warn("The scene has no entity with a Camera component, so nothing is drawn.\n"
                     "  Add { \"type\": \"Camera\" } to the \"components\" of one entity.");
                warnedNoCamera = true;
            }
            return;
        }

        glm::mat4 view = camera->getViewMatrix();
        glm::mat4 projection = camera->getProjectionMatrix(size);   // aspect = size.x / size.y
        glm::mat4 viewProjection = projection * view;

        // Task 45: 1) opaque near -> far
        for (const auto& command : opaqueCommands) drawCommand(command, viewProjection);

        // 2) sky: after the opaque objects, so pixels already covered fail the depth test.
        if (sky) {
            glm::vec3 cameraPosition = glm::vec3(camera->getOwner()->getLocalToWorldMatrix() * glm::vec4(0, 0, 0, 1));
            sky->draw(view, projection, cameraPosition);
        }

        // 3) transparent far -> near, each blended over everything behind it.
        for (const auto& command : transparentCommands) drawCommand(command, viewProjection);

        // Leave the masks on so other systems (and next frame's clear) start from a clean state.
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        glDepthMask(GL_TRUE);
    }
}
