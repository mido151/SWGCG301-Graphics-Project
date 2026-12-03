// ---------------------------------------------------------------------------------------------
// nour-assets-demo.cpp  -  standalone test for Nour's tasks (Crystal Collector)
//
// The full engine (ECS, materials, forward renderer) is being written by the rest of the team.
// Until it is merged, this small program proves that Nour's parts work on their own:
//   - loads the scene file given on the command line / in config/app.json   (task 70)
//   - loads shaders, textures, samplers and meshes through AssetLoader       (tasks 20-27)
//   - draws spinning crystals (OBJ) on a ground plane under the night sky    (tasks 24, 49-52)
//   - press R to reload the scene: frees all GPU assets and loads them again (task 28)
//   - prints clear errors for bad files                                      (task 71)
//   - OpenGL debug output on                                                 (task 82)
//   - at exit, checks that every GPU object was freed                        (task 83)
//
// Controls: R = reload scene, Space = pause the camera, Esc = quit.
// ---------------------------------------------------------------------------------------------

#include <cmath>
#include <cstdio>
#include <memory>

#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "../engine/app/app-config.hpp"
#include "../engine/asset-loader.hpp"
#include "../engine/common/errors.hpp"
#include "../engine/diagnostics/gl-debug.hpp"
#include "../engine/diagnostics/gpu-counter.hpp"
#include "../engine/mesh/mesh.hpp"
#include "../engine/shader/shader.hpp"
#include "../engine/sky/sky.hpp"
#include "../engine/texture/sampler.hpp"
#include "../engine/texture/texture2d.hpp"

#if defined(_MSC_VER) && defined(_DEBUG)
    #include <crtdbg.h>   // Visual Studio's built-in CPU memory-leak report (task 83)
#endif

using namespace our;

namespace {

    // Draws one textured mesh with the test shader.
    void drawObject(ShaderProgram* shader, Mesh* mesh, Texture2D* texture, Sampler* sampler,
                    const glm::mat4& viewProjection, const glm::mat4& model, const glm::vec4& tint) {
        shader->use();
        shader->set("transform", viewProjection * model);
        shader->set("tint", tint);
        glActiveTexture(GL_TEXTURE0);
        texture->bind();
        sampler->bind(0);
        shader->set("tex", 0);
        mesh->draw();
    }

    void runDemo(GLFWwindow* window, const AppConfig& config) {
        std::unique_ptr<SkyRenderer> sky;

        // Loads (or reloads) everything the scene file lists.
        auto loadScene = [&]() {
            sky.reset();          // the sky points at a texture asset, so drop it first
            clearAllAssets();     // task 28: free the old scene's GPU resources
            nlohmann::json scene = loadJsonFile(config.scenePath);
            deserializeAllAssets(requireField(scene, "assets", "scene '" + config.scenePath + "'"));
            if (scene.contains("renderer") && scene["renderer"].contains("sky")) {
                sky = std::make_unique<SkyRenderer>(scene["renderer"]["sky"]);
            }
            std::printf("[scene] loaded '%s'. ", config.scenePath.c_str());
            GPUCounter::print();
        };
        loadScene();

        bool paused = false, rWasDown = false, spaceWasDown = false;
        float cameraAngle = 0.0f;
        double lastTime = glfwGetTime();
        int frame = 0;

        while (!glfwWindowShouldClose(window)) {
            glfwPollEvents();
            double now = glfwGetTime();
            float dt = float(now - lastTime);
            lastTime = now;

            // --- input (react once per key press) ---
            if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS) glfwSetWindowShouldClose(window, true);
            bool rDown = glfwGetKey(window, GLFW_KEY_R) == GLFW_PRESS;
            if (rDown && !rWasDown) loadScene();
            rWasDown = rDown;
            bool spaceDown = glfwGetKey(window, GLFW_KEY_SPACE) == GLFW_PRESS;
            if (spaceDown && !spaceWasDown) paused = !paused;
            spaceWasDown = spaceDown;
            if (!paused) cameraAngle += 0.25f * dt;

            // --- camera: slowly orbits the island ---
            int width = 0, height = 0;
            glfwGetFramebufferSize(window, &width, &height);
            if (width == 0 || height == 0) continue;   // minimized
            glViewport(0, 0, width, height);
            glm::vec3 eye = {7.0f * std::cos(cameraAngle), 2.2f, 7.0f * std::sin(cameraAngle)};
            glm::mat4 view = glm::lookAt(eye, glm::vec3(0, 0.8f, 0), glm::vec3(0, 1, 0));
            glm::mat4 projection = glm::perspective(glm::radians(60.0f), float(width) / height, 0.1f, 100.0f);
            glm::mat4 viewProjection = projection * view;

            glClearColor(0, 0, 0, 1);
            glDepthMask(GL_TRUE);   // glClear respects the depth mask, so make sure it is on
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
            glEnable(GL_DEPTH_TEST);
            glDepthFunc(GL_LESS);
            glEnable(GL_CULL_FACE);
            glCullFace(GL_BACK);

            // --- opaque objects ---
            auto* shader  = AssetLoader<ShaderProgram>::get("textured");
            auto* sampler = AssetLoader<Sampler>::get("default");
            drawObject(shader, AssetLoader<Mesh>::get("ground"), AssetLoader<Texture2D>::get("ground"), sampler,
                       viewProjection, glm::scale(glm::mat4(1), glm::vec3(40, 1, 40)), {1, 1, 1, 1});

            const int crystalCount = 8;
            for (int i = 0; i < crystalCount; ++i) {
                float a = glm::two_pi<float>() * i / crystalCount;
                float t = float(now) + i;
                glm::mat4 model = glm::translate(glm::mat4(1), {3.5f * std::cos(a), 0.15f + 0.12f * std::sin(2 * t), 3.5f * std::sin(a)});
                model = glm::rotate(model, t, {0, 1, 0});
                model = glm::scale(model, glm::vec3(0.9f));
                drawObject(shader, AssetLoader<Mesh>::get("crystal"), AssetLoader<Texture2D>::get("crystal"), sampler,
                           viewProjection, model, {1, 1, 1, 1});
            }
            // The big crystal in the middle.
            drawObject(shader, AssetLoader<Mesh>::get("crystal"), AssetLoader<Texture2D>::get("crystal"), sampler,
                       viewProjection, glm::scale(glm::rotate(glm::mat4(1), -0.5f * float(now), {0, 1, 0}), glm::vec3(1.6f, 2.4f, 1.6f)),
                       {1.0f, 0.85f, 1.0f, 1.0f});

            // --- sky: after the opaque objects (tasks 45 + 51) ---
            if (sky) sky->draw(view, projection, eye);

            glfwSwapBuffers(window);
            if (config.maxFrames > 0 && ++frame >= config.maxFrames) break;
        }
    }
}

int main(int argc, char** argv) {
    // stdout is buffered when redirected to a file/pipe but stderr is not, so "[error]" lines
    // would show up before the "[config]" line printed earlier. Unbuffered keeps them in order.
    std::setvbuf(stdout, nullptr, _IONBF, 0);

#if defined(_MSC_VER) && defined(_DEBUG)
    // Task 83: in a Debug build, Visual Studio prints any leaked "new" to the Output window at exit.
    _CrtSetDbgFlag(_CRTDBG_ALLOC_MEM_DF | _CRTDBG_LEAK_CHECK_DF);
#endif

    AppConfig config;
    try {
        config = loadAppConfig(argc, argv);   // task 70 + 97
    } catch (const EngineError& e) {
        std::fprintf(stderr, "[error] %s\n", e.what());
        return 1;
    }

    if (!glfwInit()) { std::fprintf(stderr, "[error] Failed to initialize GLFW\n"); return 1; }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
    glfwWindowHint(GLFW_OPENGL_DEBUG_CONTEXT, config.glDebug ? GLFW_TRUE : GLFW_FALSE);   // task 82

    GLFWwindow* window = glfwCreateWindow(config.width, config.height, config.title.c_str(), nullptr, nullptr);
    if (!window) { std::fprintf(stderr, "[error] Failed to create the window (OpenGL 3.3 needed)\n"); glfwTerminate(); return 1; }
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);
    if (!gladLoadGL(glfwGetProcAddress)) { std::fprintf(stderr, "[error] Failed to load OpenGL\n"); glfwTerminate(); return 1; }
    if (config.glDebug) enableGLDebugOutput();

    int exitCode = 0;
    try {
        runDemo(window, config);
    } catch (const EngineError& e) {
        std::fprintf(stderr, "[error] %s\n", e.what());       // missing file, bad JSON, unknown type...
        exitCode = 1;
    } catch (const nlohmann::json::exception& e) {
        std::fprintf(stderr, "[error] A value in the scene file has the wrong type: %s\n", e.what());
        exitCode = 1;
    }

    // Task 28 + 83: free every GPU asset while the OpenGL context still exists, then check.
    clearAllAssets();
    if (!GPUCounter::report()) exitCode = exitCode ? exitCode : 2;

    glfwDestroyWindow(window);
    glfwTerminate();
    return exitCode;
}
