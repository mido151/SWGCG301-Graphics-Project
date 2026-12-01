#pragma once
// ---------------------------------------------------------------------------------------------
// app-config.hpp  (Nour - tasks 70 and 97)
//
// Task 70: where does the scene file come from? In this order:
//   1) the command line:   Game.exe assets/scenes/other.json      (or  --scene <path>)
//   2) config/app.json:    { "scene": "assets/scenes/crystal-collector.json", ... }
//   3) the default:        assets/scenes/crystal-collector.json
// In Visual Studio you can set command-line arguments in "Debug > Debug and Launch Settings".
//
// Task 97: the exe must find assets/ no matter which folder it is started from (double-click,
// Visual Studio, a terminal somewhere else). CMake copies assets/, config/ next to the exe after
// every build, and goToExecutableFolder() makes that folder the working directory at startup,
// so the relative paths in the scene file always work.
// ---------------------------------------------------------------------------------------------

#include <string>

namespace our {

    struct AppConfig {
        std::string scenePath = "assets/scenes/crystal-collector.json";
        std::string title = "Crystal Collector";
        int width = 1280, height = 720;
        bool glDebug = true;      // enable the OpenGL debug callback (task 82)
        int maxFrames = 0;        // 0 = run until closed; >0 = quit after N frames (smoke test)
    };

    // Changes the working directory to the folder that contains the running exe.
    void goToExecutableFolder();

    // Builds the config from command line + config/app.json. Call it first thing in main().
    // It reads the command line, makes a typed scene path absolute (it is relative to where the
    // user started the program), THEN calls goToExecutableFolder() and reads config/app.json.
    AppConfig loadAppConfig(int argc, char** argv);
}