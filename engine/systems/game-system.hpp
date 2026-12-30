#pragma once
// ---------------------------------------------------------------------------------------------
// game-system.hpp  (Phase 3, tasks M2 and M3: the rules of Crystal Collector)
//
// Touch every crystal before the time runs out. The rules come from the "game" section of the
// scene file, so a new level needs no C++:
//
//   A level:
//     "game": { "timeLimit": 90, "warningTime": 30,
//               "winScene": "assets/scenes/win.json", "loseScene": "assets/scenes/lose.json" }
//   A win or lose screen (Enter opens the next scene):
//     "game": { "nextScene": "assets/scenes/crystal-collector.json" }
//   A scene without a "game" section has no rules.
//
// The engine cannot draw text, so the crystals, score and time are shown in the window title.
// In the last "warningTime" seconds the edges of the screen slowly turn dark (task H4).
//
// Runs after the CollisionSystem (the player is where they really are) and before the renderer.
// ---------------------------------------------------------------------------------------------

#include <string>

#include "../ecs/system.hpp"

namespace our {

    class ForwardRenderer;

    enum class GameStatus { NoLevel, Playing, Won, Lost };

    class GameSystem : public System {
        ForwardRenderer* renderer = nullptr;   // NOT owned; only used for the vignette

        GameStatus status = GameStatus::NoLevel;
        float timeLeft = 0.0f;
        float warningTime = 30.0f;
        int total = 0, collected = 0, score = 0;
        std::string winScene, loseScene, nextScene;

        float startVignette = -1.0f;   // the value from the scene file; -1 = not read yet
        std::string lastResult;        // shown in the title of the win / lose screen
        std::string shownTitle;        // the title is changed only when the text is different

        void showTitle(Application& app, const std::string& text);

    public:
        // The renderer is added after this system (it must be last), so it is set later in main.cpp.
        void setRenderer(ForwardRenderer* r) { renderer = r; }

        void onSceneLoaded(Application& app, const nlohmann::json& sceneData) override;
        void onSceneUnloaded(Application& app) override;
        void update(Application& app, World& world, float deltaTime) override;

        // The rules without a window, so tests can run them.
        void start(const World& world, const nlohmann::json& sceneData);   // reads the "game" section
        GameStatus step(World& world, float deltaTime);                    // one frame of the game
        float vignetteStrength(float base) const;                          // darker when time is low

        GameStatus getStatus() const { return status; }
        int getTotal() const { return total; }
        int getCollected() const { return collected; }
        int getScore() const { return score; }
        float getTimeLeft() const { return timeLeft; }
    };
}
