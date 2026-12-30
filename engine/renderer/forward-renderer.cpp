#include "forward-renderer.hpp"

#include <algorithm>
#include <cmath>

#include <glad/gl.h>
#include <GLFW/glfw3.h>

#include "../../Rendering/Framebuffer.h"
#include "../../Rendering/FullscreenTriangle.h"
#include "../app/application.hpp"
#include "../common/errors.hpp"
#include "../components/camera.hpp"
#include "../components/light.hpp"
#include "../components/mesh-renderer.hpp"
#include "../ecs/entity.hpp"
#include "../ecs/world.hpp"
#include "../material/material.hpp"
#include "../mesh/mesh.hpp"
#include "../shader/shader.hpp"
#include "../sky/sky.hpp"

namespace our {

    namespace {
        float readPostprocessUniform(const nlohmann::json& uniforms, const char* name, float fallback) {
            if (!uniforms.contains(name)) return fallback;
            const auto& value = uniforms.at(name);
            if (!value.is_number()) {
                fail(std::string("Post-process uniform '") + name + "' must be a number. Got: " + value.dump());
            }
            const float result = value.get<float>();
            if (!std::isfinite(result)) {
                fail(std::string("Post-process uniform '") + name + "' must be finite.");
            }
            return result;
        }

        class RenderStateGuard {
            GLint drawFramebuffer = 0;
            GLint readFramebuffer = 0;
            GLint viewport[4] = {};
            GLint program = 0;
            GLint vertexArray = 0;
            GLint activeTexture = GL_TEXTURE0;
            GLint texture0 = 0;
            GLint sampler0 = 0;
            GLint depthFunction = GL_LESS;
            GLint cullFace = GL_BACK;
            GLint frontFace = GL_CCW;
            GLint blendEquationRgb = GL_FUNC_ADD;
            GLint blendEquationAlpha = GL_FUNC_ADD;
            GLint blendSourceRgb = GL_ONE;
            GLint blendDestinationRgb = GL_ZERO;
            GLint blendSourceAlpha = GL_ONE;
            GLint blendDestinationAlpha = GL_ZERO;
            GLboolean depthEnabled = GL_FALSE;
            GLboolean cullEnabled = GL_FALSE;
            GLboolean blendEnabled = GL_FALSE;
            GLboolean depthWrite = GL_TRUE;
            GLboolean colorWrite[4] = {GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE};
            GLfloat blendColor[4] = {};
            GLfloat clearColor[4] = {};
            GLdouble clearDepth = 1.0;
            bool leaveDefaultFramebuffer = false;
            GLsizei defaultWidth = 0;
            GLsizei defaultHeight = 0;

        public:
            RenderStateGuard() {
                glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &drawFramebuffer);
                glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &readFramebuffer);
                glGetIntegerv(GL_VIEWPORT, viewport);
                glGetIntegerv(GL_CURRENT_PROGRAM, &program);
                glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &vertexArray);
                glGetIntegerv(GL_ACTIVE_TEXTURE, &activeTexture);
                glActiveTexture(GL_TEXTURE0);
                glGetIntegerv(GL_TEXTURE_BINDING_2D, &texture0);
                glGetIntegerv(GL_SAMPLER_BINDING, &sampler0);
                glActiveTexture(static_cast<GLenum>(activeTexture));
                glGetIntegerv(GL_DEPTH_FUNC, &depthFunction);
                glGetIntegerv(GL_CULL_FACE_MODE, &cullFace);
                glGetIntegerv(GL_FRONT_FACE, &frontFace);
                glGetIntegerv(GL_BLEND_EQUATION_RGB, &blendEquationRgb);
                glGetIntegerv(GL_BLEND_EQUATION_ALPHA, &blendEquationAlpha);
                glGetIntegerv(GL_BLEND_SRC_RGB, &blendSourceRgb);
                glGetIntegerv(GL_BLEND_DST_RGB, &blendDestinationRgb);
                glGetIntegerv(GL_BLEND_SRC_ALPHA, &blendSourceAlpha);
                glGetIntegerv(GL_BLEND_DST_ALPHA, &blendDestinationAlpha);
                depthEnabled = glIsEnabled(GL_DEPTH_TEST);
                cullEnabled = glIsEnabled(GL_CULL_FACE);
                blendEnabled = glIsEnabled(GL_BLEND);
                glGetBooleanv(GL_DEPTH_WRITEMASK, &depthWrite);
                glGetBooleanv(GL_COLOR_WRITEMASK, colorWrite);
                glGetFloatv(GL_BLEND_COLOR, blendColor);
                glGetFloatv(GL_COLOR_CLEAR_VALUE, clearColor);
                glGetDoublev(GL_DEPTH_CLEAR_VALUE, &clearDepth);
            }

            ~RenderStateGuard() {
                if (leaveDefaultFramebuffer) {
                    glBindFramebuffer(GL_FRAMEBUFFER, 0);
                    glViewport(0, 0, defaultWidth, defaultHeight);
                } else {
                    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, static_cast<GLuint>(drawFramebuffer));
                    glBindFramebuffer(GL_READ_FRAMEBUFFER, static_cast<GLuint>(readFramebuffer));
                    glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
                }
                glUseProgram(static_cast<GLuint>(program));
                glBindVertexArray(static_cast<GLuint>(vertexArray));
                glActiveTexture(GL_TEXTURE0);
                glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(texture0));
                glBindSampler(0, static_cast<GLuint>(sampler0));
                glActiveTexture(static_cast<GLenum>(activeTexture));
                if (depthEnabled) glEnable(GL_DEPTH_TEST); else glDisable(GL_DEPTH_TEST);
                if (cullEnabled) glEnable(GL_CULL_FACE); else glDisable(GL_CULL_FACE);
                if (blendEnabled) glEnable(GL_BLEND); else glDisable(GL_BLEND);
                glDepthMask(depthWrite);
                glColorMask(colorWrite[0], colorWrite[1], colorWrite[2], colorWrite[3]);
                glDepthFunc(static_cast<GLenum>(depthFunction));
                glCullFace(static_cast<GLenum>(cullFace));
                glFrontFace(static_cast<GLenum>(frontFace));
                glBlendEquationSeparate(static_cast<GLenum>(blendEquationRgb),
                                        static_cast<GLenum>(blendEquationAlpha));
                glBlendFuncSeparate(static_cast<GLenum>(blendSourceRgb),
                                    static_cast<GLenum>(blendDestinationRgb),
                                    static_cast<GLenum>(blendSourceAlpha),
                                    static_cast<GLenum>(blendDestinationAlpha));
                glBlendColor(blendColor[0], blendColor[1], blendColor[2], blendColor[3]);
                glClearColor(clearColor[0], clearColor[1], clearColor[2], clearColor[3]);
                glClearDepth(clearDepth);
            }

            void keepDefaultFramebufferBound(GLsizei width, GLsizei height) {
                leaveDefaultFramebuffer = true;
                defaultWidth = width;
                defaultHeight = height;
            }
        };
    }

    ForwardRenderer::ForwardRenderer() = default;
    ForwardRenderer::~ForwardRenderer() = default;   // here, where SkyRenderer is a complete type

    // ---------------------------------------------------------------- scene load / unload

    void ForwardRenderer::onSceneLoaded(Application& app, const nlohmann::json& sceneData) {
        (void)app;
        warnedNoCamera = false;
        sky.reset();
        clearColor = {0.05f, 0.07f, 0.15f, 1.0f};
        ambientLight = {0.05f, 0.05f, 0.1f};
        warnedTooManyLights = false;
        postprocessSettings = PostProcessSettings{};
        if (!sceneData.contains("renderer")) return;

        const auto& config = sceneData["renderer"];
        if (config.contains("clearColor")) {
            const auto& c = config["clearColor"];
            if (!c.is_array() || c.size() != 4) fail("\"clearColor\" in \"renderer\" must be 4 numbers, like [0, 0, 0, 1]. Got: " + c.dump());
            clearColor = {c[0].get<float>(), c[1].get<float>(), c[2].get<float>(), c[3].get<float>()};
        }
        if (config.contains("ambientLight")) {   // Phase 3, R2
            const auto& a = config["ambientLight"];
            if (!a.is_array() || a.size() != 3 || !a[0].is_number() || !a[1].is_number() || !a[2].is_number())
                fail("\"ambientLight\" in \"renderer\" must be 3 numbers, like [0.05, 0.05, 0.1]. Got: " + a.dump());
            ambientLight = {a[0].get<float>(), a[1].get<float>(), a[2].get<float>()};
        }
        if (config.contains("sky")) sky = std::make_unique<SkyRenderer>(config["sky"]);   // Nour (tasks 49-52)
        if (config.contains("postprocess")) {
            const auto& postprocess = config["postprocess"];
            if (!postprocess.is_object()) {
                fail("'postprocess' in 'renderer' must be an object containing effect settings.");
            }

            postprocessSettings.enabled = true; // Existing configs with fs/uniforms imply enabled.
            if (postprocess.contains("enabled")) {
                if (!postprocess["enabled"].is_boolean()) {
                    fail("'enabled' in 'renderer.postprocess' must be true or false.");
                }
                postprocessSettings.enabled = postprocess["enabled"].get<bool>();
            }
            if (postprocess.contains("fs")) {
                if (!postprocess["fs"].is_string() || postprocess["fs"].get<std::string>().empty()) {
                    fail("'fs' in 'renderer.postprocess' must be a non-empty fragment shader path.");
                }
                postprocessSettings.fragmentShaderPath = postprocess["fs"].get<std::string>();
            }
            if (postprocess.contains("uniforms")) {
                const auto& uniforms = postprocess["uniforms"];
                if (!uniforms.is_object()) {
                    fail("'uniforms' in 'renderer.postprocess' must be an object.");
                }
                for (auto it = uniforms.begin(); it != uniforms.end(); ++it) {
                    if (it.key() != "uVignetteStrength" && it.key() != "uVignetteRadius" &&
                        it.key() != "uVignetteSoftness") {
                        fail("Unsupported post-process uniform '" + it.key() +
                             "'. Supported uniforms: uVignetteStrength, uVignetteRadius, uVignetteSoftness.");
                    }
                }
                postprocessSettings.vignetteStrength = readPostprocessUniform(
                    uniforms, "uVignetteStrength", postprocessSettings.vignetteStrength);
                postprocessSettings.vignetteRadius = readPostprocessUniform(
                    uniforms, "uVignetteRadius", postprocessSettings.vignetteRadius);
                postprocessSettings.vignetteSoftness = readPostprocessUniform(
                    uniforms, "uVignetteSoftness", postprocessSettings.vignetteSoftness);
            }
            if (postprocessSettings.vignetteStrength < 0.0f || postprocessSettings.vignetteStrength > 1.0f) {
                fail("'uVignetteStrength' in 'renderer.postprocess.uniforms' must be between 0 and 1.");
            }
            if (postprocessSettings.vignetteRadius < 0.0f) {
                fail("'uVignetteRadius' in 'renderer.postprocess.uniforms' cannot be negative.");
            }
            if (postprocessSettings.vignetteSoftness <= 0.0f) {
                fail("'uVignetteSoftness' in 'renderer.postprocess.uniforms' must be positive.");
            }
        }
    }

    void ForwardRenderer::onSceneUnloaded(Application& app) {
        (void)app;
        // Every pointer below points into the world or the assets, which are about to be deleted.
        opaqueCommands.clear();
        transparentCommands.clear();
        lights.clear();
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
        lights.clear();
        CameraComponent* camera = nullptr;

        // Task 41: one loop over the entities finds the camera and every drawable.
        for (const auto& entity : world.getEntities()) {
            if (world.isMarkedForRemoval(entity.get())) continue;   // deleted at the end of this frame
            if (!camera) camera = entity->getComponent<CameraComponent>();

            if (auto* light = entity->getComponent<LightComponent>()) lights.push_back(light);   // Phase 3, R2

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
        if (lights.size() > size_t(MAX_LIGHTS)) {
            if (!warnedTooManyLights)
                warn("The scene has " + std::to_string(lights.size()) + " lights, but the shader supports " +
                     std::to_string(MAX_LIGHTS) + ". Only the first " + std::to_string(MAX_LIGHTS) + " are used.");
            warnedTooManyLights = true;
            lights.resize(MAX_LIGHTS);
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

    // Phase 3, R2: everything about the lights that is the same for every object in this frame.
    void ForwardRenderer::sendLights(ShaderProgram& shader, const glm::vec3& cameraPosition) const {
        shader.set("cameraPosition", cameraPosition);
        shader.set("ambientLight", ambientLight);
        shader.set("lightCount", int(lights.size()));
        for (size_t i = 0; i < lights.size(); ++i) {
            const LightComponent& light = *lights[i];
            const std::string name = "lights[" + std::to_string(i) + "].";
            shader.set(name + "type", int(light.lightType));
            shader.set(name + "position", light.getWorldPosition());
            shader.set(name + "direction", light.getWorldDirection());
            shader.set(name + "color", light.color);
            shader.set(name + "attenuation", light.attenuation);
            shader.set(name + "coneAngles", light.coneAngles);
        }
    }

    // Task 46: draw one object.
    // litShaderReady = the shader that already has this frame's lights. A uniform keeps its value
    // in its program, so the lights are sent once, not again for every rock and tree.
    void ForwardRenderer::drawCommand(const RenderCommand& command, const glm::mat4& viewProjection,
                                      const glm::vec3& cameraPosition, ShaderProgram*& litShaderReady) const {
        command.material->setup();   // pipeline state + shader + material uniforms + textures
        if (command.material->isLit()) {
            ShaderProgram& shader = *command.material->shader;
            if (litShaderReady != &shader) {
                sendLights(shader, cameraPosition);
                litShaderReady = &shader;
            }
            shader.set("objectToWorld", command.localToWorld);
            // Normals need the inverse transpose, so they stay perpendicular to the surface when
            // the object is scaled differently on each axis.
            shader.set("objectToWorldInvTranspose", glm::transpose(glm::inverse(command.localToWorld)));
        }
        command.material->shader->set("transform", viewProjection * command.localToWorld);
        command.mesh->draw();
    }

    void ForwardRenderer::setVignetteStrength(float strength) {   // Phase 3, H4
        postprocessSettings.enabled = true;
        postprocessSettings.vignetteStrength = std::clamp(strength, 0.0f, 1.0f);
    }

    void ForwardRenderer::update(Application& app, World& world, float deltaTime) {
        (void)deltaTime;
        renderToWindow(world, app.getWindow());
    }

    bool ForwardRenderer::renderToWindow(World& world, GLFWwindow* window) {
        if (window == nullptr) return false;
        if (!sceneFramebuffer) sceneFramebuffer = std::make_unique<::Framebuffer>();
        if (!sceneFramebuffer->resizeToWindow(window)) return false;

        const GLsizei width = sceneFramebuffer->getWidth();
        const GLsizei height = sceneFramebuffer->getHeight();
        if (width <= 0 || height <= 0 || !sceneFramebuffer->isComplete()) return false;

        if (!fullscreenTriangle) fullscreenTriangle = std::make_unique<::FullscreenTriangle>();
        if (!fullscreenTriangle->init()) fail("Failed to initialize the post-process fullscreen triangle.");

        const std::string fragmentShaderPath = postprocessSettings.enabled
            ? postprocessSettings.fragmentShaderPath : "shaders/postprocess.frag";
        if (!postprocessShader || loadedPostprocessFragmentShader != fragmentShaderPath) {
            auto shader = std::make_unique<ShaderProgram>();
            shader->attach("shaders/postprocess.vert", GL_VERTEX_SHADER);
            shader->attach(fragmentShaderPath, GL_FRAGMENT_SHADER);
            shader->link();
            postprocessShader = std::move(shader);
            loadedPostprocessFragmentShader = fragmentShaderPath;
        }

        // Restore tracked GL state after both the offscreen scene pass and final presentation pass.
        RenderStateGuard restoreState;
        sceneFramebuffer->bind();
        glViewport(0, 0, width, height);
        render(world, {width, height});

        // The scene texture must no longer be attached to the active draw framebuffer when sampled.
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glViewport(0, 0, width, height);
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        glDepthMask(GL_FALSE);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_CULL_FACE);
        glDisable(GL_BLEND);

        postprocessShader->use();
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, sceneFramebuffer->getColorTextureId());
        // The last object may have left its sampler on unit 0. A sampler with mipmap filtering on
        // this texture (which has no mipmaps) would make the whole screen black.
        glBindSampler(0, 0);
        postprocessShader->set("uSceneTexture", 0);
        // A disabled effect uses the same presentation pass with zero strength, leaving scene color unchanged.
        postprocessShader->set("uVignetteStrength", postprocessSettings.enabled
            ? postprocessSettings.vignetteStrength : 0.0f);
        postprocessShader->set("uVignetteRadius", postprocessSettings.vignetteRadius);
        postprocessShader->set("uVignetteSoftness", postprocessSettings.vignetteSoftness);
        postprocessShader->set("uResolution", glm::vec2(static_cast<float>(width), static_cast<float>(height)));
        fullscreenTriangle->draw();
        restoreState.keepDefaultFramebufferBound(width, height);
        return true;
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

        const glm::vec3 cameraPosition = glm::vec3(camera->getOwner()->getLocalToWorldMatrix() * glm::vec4(0, 0, 0, 1));
        ShaderProgram* litShaderReady = nullptr;

        // Task 45: 1) opaque near -> far
        for (const auto& command : opaqueCommands) drawCommand(command, viewProjection, cameraPosition, litShaderReady);

        // 2) sky: after the opaque objects, so pixels already covered fail the depth test.
        if (sky) sky->draw(view, projection, cameraPosition);

        // 3) transparent far -> near, each blended over everything behind it.
        for (const auto& command : transparentCommands) drawCommand(command, viewProjection, cameraPosition, litShaderReady);

        // Leave the masks on so other systems (and next frame's clear) start from a clean state.
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        glDepthMask(GL_TRUE);
    }
}
