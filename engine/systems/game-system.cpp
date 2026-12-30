#include "game-system.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include <GLFW/glfw3.h>

#include "../app/application.hpp"
#include "../common/errors.hpp"
#include "../components/collectible.hpp"
#include "../components/collider.hpp"
#include "../ecs/entity.hpp"
#include "../ecs/world.hpp"
#include "../renderer/forward-renderer.hpp"
#include "collision-system.hpp"

namespace our {

    static float readSeconds(const nlohmann::json& game, const char* field) {
        const auto& value = game[field];
        if (!value.is_number() || !std::isfinite(value.get<float>()) || value.get<float>() <= 0.0f)
            fail(std::string("\"") + field + "\" in \"game\" must be a number of seconds above 0. Got: " + value.dump());
        return value.get<float>();
    }

    // ---------------------------------------------------------------- the rules

    void GameSystem::start(const World& world, const nlohmann::json& sceneData) {
        status = GameStatus::NoLevel;
        timeLeft = 0.0f;
        warningTime = 30.0f;
        total = collected = score = 0;
        winScene.clear();
        loseScene.clear();
        nextScene.clear();
        if (!sceneData.contains("game")) return;

        const auto& game = sceneData["game"];
        if (!game.is_object()) fail("The \"game\" section must be an object. Got: " + game.dump());
        if (game.contains("nextScene")) nextScene = game["nextScene"].get<std::string>();
        if (!game.contains("timeLimit")) return;   // a win or lose screen

        timeLeft = readSeconds(game, "timeLimit");
        if (game.contains("warningTime")) warningTime = readSeconds(game, "warningTime");
        winScene = requireField(game, "winScene", "the \"game\" section").get<std::string>();
        loseScene = requireField(game, "loseScene", "the \"game\" section").get<std::string>();

        for (const auto& entity : world.getEntities()) {
            if (!entity->getComponent<CollectibleComponent>()) continue;
            if (!entity->getComponent<ColliderComponent>())
                fail("Entity '" + entity->name + "' is Collectible but has no Collider, so nobody can touch it.");
            ++total;
        }
        if (total == 0) fail("This level cannot be won: no entity has a Collectible component.");
        if (!findPlayer(world)) fail("This level has no player: one entity needs a Free Camera Controller and a Collider.");
        status = GameStatus::Playing;
    }

    GameStatus GameSystem::step(World& world, float deltaTime) {
        if (status != GameStatus::Playing) return status;

        if (const Entity* player = findPlayer(world)) {
            for (const auto& entity : world.getEntities()) {
                const auto* collectible = entity->getComponent<CollectibleComponent>();
                if (!collectible || world.isMarkedForRemoval(entity.get()) || !overlaps(*player, *entity)) continue;
                ++collected;
                score += collectible->points;
                // Only marked here: deleting it now would break the loop we are in. Its glow (a
                // child entity with a Light) is deleted together with it.
                world.markForRemoval(entity.get());
            }
        }

        timeLeft = std::max(timeLeft - deltaTime, 0.0f);
        // Win is checked first: taking the last crystal in the last moment still counts.
        if (collected == total) status = GameStatus::Won;
        else if (timeLeft <= 0.0f) status = GameStatus::Lost;
        return status;
    }

    float GameSystem::vignetteStrength(float base) const {
        if (timeLeft >= warningTime) return base;
        return base + (1.0f - base) * (1.0f - timeLeft / warningTime);   // from base up to 1
    }

    // ---------------------------------------------------------------- the system

    void GameSystem::showTitle(Application& app, const std::string& text) {
        if (text == shownTitle || !app.getWindow()) return;
        glfwSetWindowTitle(app.getWindow(), text.c_str());
        shownTitle = text;
    }

    void GameSystem::onSceneLoaded(Application& app, const nlohmann::json& sceneData) {
        startVignette = -1.0f;
        start(app.getWorld(), sceneData);
        if (status == GameStatus::NoLevel) {
            std::string title = app.getConfig().title;
            if (!nextScene.empty()) title += (lastResult.empty() ? "" : " - " + lastResult) + " - Press Enter to play again";
            showTitle(app, title);
        }
    }

    void GameSystem::onSceneUnloaded(Application& app) {
        (void)app;
        status = GameStatus::NoLevel;
    }

    void GameSystem::update(Application& app, World& world, float deltaTime) {
        if (status == GameStatus::NoLevel) {
            const Input& input = app.getInput();
            if (!nextScene.empty() && (input.wasKeyPressed(GLFW_KEY_ENTER) || input.wasKeyPressed(GLFW_KEY_KP_ENTER)))
                app.requestSceneChange(nextScene);
            return;
        }
        if (status != GameStatus::Playing) return;   // the scene change happens at the end of this frame

        const int before = collected;
        step(world, deltaTime);
        if (collected != before) std::printf("[game] crystal %d of %d, %.0f s left\n", collected, total, timeLeft);

        if (renderer) {
            // Read here and not in onSceneLoaded: the renderer loads its settings after this system.
            if (startVignette < 0.0f) startVignette = renderer->getVignetteStrength();
            if (timeLeft < warningTime) renderer->setVignetteStrength(vignetteStrength(startVignette));
        }

        const std::string crystals = std::to_string(collected) + " / " + std::to_string(total);
        showTitle(app, app.getConfig().title + " - Crystals " + crystals + " - Score " + std::to_string(score) +
                       " - Time " + std::to_string(int(std::ceil(timeLeft))));

        if (status == GameStatus::Won) {
            lastResult = "You win! Score " + std::to_string(score) + ", " + std::to_string(int(timeLeft)) + " s left";
            std::printf("[game] won\n");
            app.requestSceneChange(winScene);
        } else if (status == GameStatus::Lost) {
            lastResult = "Time is up! Crystals " + crystals;
            std::printf("[game] lost\n");
            app.requestSceneChange(loseScene);
        }
    }
}
