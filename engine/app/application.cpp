#include "application.hpp"

#include <algorithm>
#include <cstdio>
#include <string>
#include <typeinfo>

#include <glad/gl.h>
#include <GLFW/glfw3.h>

// asset-loader.hpp needs the full asset classes (its static maps delete them), so include them first.
#include "../mesh/mesh.hpp"
#include "../shader/shader.hpp"
#include "../texture/sampler.hpp"
#include "../texture/texture2d.hpp"
#include "../asset-loader.hpp"
#include "../common/errors.hpp"
#include "../diagnostics/gl-debug.hpp"
#include "../diagnostics/gpu-counter.hpp"
#include "../ecs/component-factory.hpp"

namespace our {

    // ---------------------------------------------------------------- window (task 63)

    bool Application::createWindow() {
        if (!glfwInit()) {
            std::fprintf(stderr, "[error] Failed to initialize GLFW\n");
            return false;
        }
        // OpenGL 3.3 core profile, forward compatible (no deprecated functions).
        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
        glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
        glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
        glfwWindowHint(GLFW_OPENGL_DEBUG_CONTEXT, config.glDebug ? GLFW_TRUE : GLFW_FALSE);   // Nour, task 82

        window = glfwCreateWindow(config.width, config.height, config.title.c_str(), nullptr, nullptr);
        if (!window) {
            std::fprintf(stderr, "[error] Failed to create the window (OpenGL 3.3 is needed)\n");
            glfwTerminate();
            return false;
        }
        glfwMakeContextCurrent(window);
        glfwSetWindowUserPointer(window, this);   // lets GLFW callbacks find this Application
        glfwSwapInterval(1);                      // vsync

        if (!gladLoadGL(glfwGetProcAddress)) {
            std::fprintf(stderr, "[error] Failed to load the OpenGL functions (GLAD)\n");
            glfwDestroyWindow(window);
            window = nullptr;
            glfwTerminate();
            return false;
        }
        if (config.glDebug) enableGLDebugOutput();
        std::printf("[app] OpenGL %s on %s\n", reinterpret_cast<const char*>(glGetString(GL_VERSION)),
                    reinterpret_cast<const char*>(glGetString(GL_RENDERER)));

        input.attach(window);
        return true;
    }

    glm::ivec2 Application::getFramebufferSize() const {
        glm::ivec2 size(0);
        if (window) glfwGetFramebufferSize(window, &size.x, &size.y);
        return size;
    }

    void Application::quit() {
        if (window) glfwSetWindowShouldClose(window, GLFW_TRUE);
    }

    // ---------------------------------------------------------------- scenes (task 64)

    void Application::loadScene(const std::string& path) {
        unloadScene();
        std::printf("[scene] loading '%s'\n", path.c_str());
        nlohmann::json scene = loadJsonFile(path);   // missing file / bad JSON -> clear error
        currentScenePath = path;

        try {
            // 1) assets first: components point at assets by name.
            deserializeAllAssets(requireField(scene, "assets", "scene '" + path + "'"));
            // 2) the entities and the scene graph.
            if (scene.contains("world")) world.deserialize(scene["world"]);
        } catch (...) {
            // Leave nothing half-loaded behind, then let the caller report the error.
            world.clear();
            clearAllAssets();
            throw;
        }
        sceneLoaded = true;

        // 3) systems read their own settings (e.g. the renderer reads "renderer").
        for (auto& system : systems) system->onSceneLoaded(*this, scene);

        printWorld(world);
        GPUCounter::print();
    }

    void Application::unloadScene() {
        if (!sceneLoaded) return;
        for (auto& system : systems) system->onSceneUnloaded(*this);   // drop pointers first
        world.clear();       // components point at assets, so entities go before assets
        clearAllAssets();    // frees every GPU object of the scene (Nour, task 28)
        sceneLoaded = false;
    }

    // ---------------------------------------------------------------- game loop (task 63)

    int Application::run() {
        if (!createWindow()) return 1;
        int exitCode = 0;

        // A scene file mistake prints a clear message. On the FIRST load we exit; on a reload
        // (F5 or requestSceneChange) we keep the window open so you can fix the file and press F5.
        auto reportError = [](const char* message) { std::fprintf(stderr, "[error] %s\n", message); };

        try {
            registerAllComponents();
            loadScene(config.scenePath);

            double lastTime = glfwGetTime();
            int frame = 0;

            while (!glfwWindowShouldClose(window)) {
                glfwPollEvents();

                // deltaTime: seconds since the last frame. Capped at 0.1 s so that dragging the
                // window (which freezes the loop) does not make objects jump far on the next frame.
                double now = glfwGetTime();
                float deltaTime = std::min(float(now - lastTime), 0.1f);
                lastTime = now;

                input.beginFrame();
                if (input.wasKeyPressed(GLFW_KEY_ESCAPE)) quit();
                if (input.wasKeyPressed(GLFW_KEY_F5)) requestSceneChange(currentScenePath);

                glm::ivec2 size = getFramebufferSize();
                if (size.x > 0 && size.y > 0) {   // (0, 0) while minimized: skip drawing
                    glViewport(0, 0, size.x, size.y);
                    if (systems.empty()) {        // nothing draws yet: clear so the window is not garbage
                        glClearColor(0.05f, 0.07f, 0.15f, 1.0f);
                        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
                    }
                    for (auto& system : systems) system->update(*this, world, deltaTime);
                    glfwSwapBuffers(window);
                }

                // End of frame: now it is safe to delete entities and to switch scenes.
                world.deleteMarkedEntities();
                if (!pendingScenePath.empty()) {
                    std::string path = pendingScenePath;
                    pendingScenePath.clear();
                    try {
                        loadScene(path);
                    } catch (const EngineError& e) {
                        reportError(e.what());
                        std::fprintf(stderr, "[scene] The scene is empty now. Fix the file and press F5 to reload.\n");
                    } catch (const nlohmann::json::exception& e) {
                        reportError(e.what());
                        std::fprintf(stderr, "[scene] The scene is empty now. Fix the file and press F5 to reload.\n");
                    }
                }

                if (config.maxFrames > 0 && ++frame >= config.maxFrames) break;   // smoke tests
            }
        } catch (const EngineError& e) {
            reportError(e.what());
            exitCode = 1;
        } catch (const nlohmann::json::exception& e) {
            std::fprintf(stderr, "[error] A value in the scene file has the wrong type: %s\n", e.what());
            exitCode = 1;
        }

        // ---- task 65: clean shutdown (see the order in application.hpp) ----
        unloadScene();
        systems.clear();
        if (!GPUCounter::report() && exitCode == 0) exitCode = 2;   // Nour, task 83
        shutdown();
        return exitCode;
    }

    void Application::shutdown() {
        if (!window) return;   // already shut down (or never started)
        unloadScene();
        systems.clear();
        glfwDestroyWindow(window);   // destroys the OpenGL context: must be after every GPU object
        window = nullptr;
        glfwTerminate();
    }

    // ---------------------------------------------------------------- debug print

    // "struct our::CameraComponent" -> "CameraComponent"
    static std::string shortTypeName(const Component& component) {
        std::string name = typeid(component).name();
        size_t cut = name.find_last_of(": ");
        return cut == std::string::npos ? name : name.substr(cut + 1);
    }

    static void printEntity(const World& world, const Entity* entity, int depth) {
        const auto& p = entity->localTransform.position;
        std::printf("[world] %*s- %s  (%.1f, %.1f, %.1f)", depth * 2, "",
                    entity->name.empty() ? "(no name)" : entity->name.c_str(), p.x, p.y, p.z);
        for (const auto& component : entity->getComponents()) std::printf(" [%s]", shortTypeName(*component).c_str());
        std::printf("\n");
        for (const Entity* child : world.getChildren(entity)) printEntity(world, child, depth + 1);
    }

    void printWorld(const World& world) {
        std::printf("[world] %zu entities\n", world.getEntities().size());
        for (const Entity* root : world.getChildren(nullptr)) printEntity(world, root, 0);
    }
}
