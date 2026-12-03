#pragma once
// ---------------------------------------------------------------------------------------------
// application.hpp  (Mohamed - tasks 63, 64, 65: the application class)
//
// The Application owns everything that lives for the whole program:
//   the window + OpenGL context, the input, the World, the systems and the current scene.
//
// One frame (task 63):
//   1. poll events, compute deltaTime (seconds since the last frame)
//   2. run every system:  system->update(app, world, deltaTime)
//   3. delete the entities marked during this frame   (World deferred deletion, task 19)
//   4. if someone asked for another scene, switch now (task 64) - never in the middle of a frame
//   5. swap buffers
//
// Keys handled by the application itself:
//   Esc = quit,   F5 = reload the current scene from disk (edit the JSON, press F5, see it).
//
// Shutdown order (task 65) - the order matters:
//   systems drop their pointers -> world.clear() (components point at assets)
//   -> clearAllAssets() -> destroy systems (they may own GPU objects, e.g. a framebuffer)
//   -> GPU leak report -> destroy the window (this destroys the OpenGL context, so it is LAST).
// ---------------------------------------------------------------------------------------------

#include <memory>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include <glm/glm.hpp>
#include <nlohmann/json.hpp>

#include "../ecs/system.hpp"
#include "../ecs/world.hpp"
#include "app-config.hpp"
#include "input.hpp"

struct GLFWwindow;

namespace our {

    class Application {
        AppConfig config;
        GLFWwindow* window = nullptr;
        Input input;
        World world;
        std::vector<std::unique_ptr<System>> systems;

        std::string currentScenePath;   // the scene that is loaded now (empty = none)
        std::string pendingScenePath;   // set by requestSceneChange, applied at the end of the frame
        bool sceneLoaded = false;

        bool createWindow();            // GLFW window + OpenGL 3.3 core context + GLAD
        void loadScene(const std::string& path);
        void unloadScene();
        void shutdown();

    public:
        explicit Application(AppConfig config) : config(std::move(config)) {}
        ~Application() { shutdown(); }
        Application(const Application&) = delete;
        Application& operator=(const Application&) = delete;

        // Opens the window, loads the first scene and runs the game loop until the window closes.
        // Returns the exit code for main(): 0 = OK, 1 = error (already printed), 2 = GPU leak.
        int run();

        // Adds a system. Systems update in the order they are added, so add the renderer last.
        //   auto* renderer = app.addSystem<ForwardRenderer>();
        template<typename T, typename... Args>
        T* addSystem(Args&&... args) {
            static_assert(std::is_base_of_v<System, T>, "T must inherit from our::System");
            T* system = new T(std::forward<Args>(args)...);
            systems.emplace_back(system);
            return system;
        }

        // Asks to load another scene. The switch happens at the end of the current frame.
        void requestSceneChange(const std::string& path) { pendingScenePath = path; }

        // Asks the game loop to stop after this frame.
        void quit();

        World& getWorld() { return world; }
        Input& getInput() { return input; }
        GLFWwindow* getWindow() const { return window; }
        const AppConfig& getConfig() const { return config; }
        const std::string& getScenePath() const { return currentScenePath; }

        // Size in PIXELS of the area we draw into (use it for glViewport and the aspect ratio).
        // It can differ from the window size on high-DPI screens. It is (0, 0) while minimized.
        glm::ivec2 getFramebufferSize() const;
    };

    // Prints the scene graph as an indented tree (used after loading a scene).
    void printWorld(const World& world);
}
