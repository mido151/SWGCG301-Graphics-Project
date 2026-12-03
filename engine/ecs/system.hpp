#pragma once
// ---------------------------------------------------------------------------------------------
// system.hpp  (Mohamed - the base class for systems)
//
// Components hold DATA. Systems hold LOGIC: every frame a system loops over the world's
// entities and works on the ones that have the components it cares about. Examples:
//   - ForwardRenderer        (Rahma):  draws every entity with a Mesh Renderer, then the sky
//   - FreeCameraController   (Hesham): moves the entity with a Free Camera Controller
//   - MovementSystem         (Hesham): applies Movement components
//
// How to add one: inherit from System, then in main.cpp:
//     app.addSystem<MySystem>();
// Systems run every frame in the order they were added (so add the renderer LAST).
// ---------------------------------------------------------------------------------------------

#include <nlohmann/json.hpp>

namespace our {

    class Application;
    class World;

    class System {
    public:
        virtual ~System() = default;

        // Called after a scene is loaded (assets + world are ready). sceneData is the WHOLE scene
        // file, so each system reads its own part, e.g. the renderer reads sceneData["renderer"].
        virtual void onSceneLoaded(Application& app, const nlohmann::json& sceneData) { (void)app; (void)sceneData; }

        // Called every frame. deltaTime = seconds since the last frame.
        virtual void update(Application& app, World& world, float deltaTime) = 0;

        // Called before a scene is unloaded (scene change or exit). Drop every pointer to assets
        // or entities here, because they are about to be deleted.
        virtual void onSceneUnloaded(Application& app) { (void)app; }
    };
}
