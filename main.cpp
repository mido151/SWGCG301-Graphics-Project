// ---------------------------------------------------------------------------------------------
// main.cpp  (Mohamed - the game's entry point)
//
// 1. Read the config: which scene to load, window size, debug options (Nour, task 70).
// 2. Create the Application and add the systems, in the order they should run every frame.
// 3. Run. The Application opens the window, loads the scene and runs the game loop.
//
// The Phase 1 program (five 2D shapes) now lives in phase1/ and builds as "phase1_shapes".
// ---------------------------------------------------------------------------------------------

#include <cstdio>

#include "engine/app/app-config.hpp"
#include "engine/app/application.hpp"
#include "engine/common/errors.hpp"
#include "engine/systems/collision-system.hpp"
#include "engine/systems/free-camera-controller-system.hpp"
#include "engine/systems/game-system.hpp"
#include "engine/systems/movement-system.hpp"
#include "engine/renderer/forward-renderer.hpp"

int main(int argc, char** argv) {
    // Unbuffered stdout keeps "[info]" and "[error]" lines in the right order in a terminal or log.
    std::setvbuf(stdout, nullptr, _IONBF, 0);

    our::AppConfig config;
    try {
        config = our::loadAppConfig(argc, argv);
    } catch (const our::EngineError& e) {
        std::fprintf(stderr, "[error] %s\n", e.what());
        return 1;
    }

    our::Application app(config);

    // Systems run every frame in this order. The renderer must be LAST:
    // move the player and the objects -> fix collisions -> game rules -> draw.
    app.addSystem<our::FreeCameraControllerSystem>();      // Hesham (task 59)
    app.addSystem<our::MovementSystem>();                   // Hesham (task 40)
    app.addSystem<our::CollisionSystem>();                  // Phase 3, H3
    auto* game = app.addSystem<our::GameSystem>();          // Phase 3, M2 and M3
    auto* renderer = app.addSystem<our::ForwardRenderer>(); // Rahma  (tasks 41-48) - keep it LAST
    game->setRenderer(renderer);                            // the game darkens the edges when time is low

    return app.run();
}
