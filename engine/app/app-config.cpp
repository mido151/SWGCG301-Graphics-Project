#include "app-config.hpp"

#include <cstdio>
#include <filesystem>

#include "../common/errors.hpp"

#if defined(_WIN32)
    #define WIN32_LEAN_AND_MEAN
    #define NOMINMAX
    #include <windows.h>
#elif defined(__APPLE__)
    #include <mach-o/dyld.h>
#endif

namespace fs = std::filesystem;

namespace our {

    namespace {
        fs::path executablePath() {
#if defined(_WIN32)
            wchar_t buffer[MAX_PATH];
            DWORD length = GetModuleFileNameW(nullptr, buffer, MAX_PATH);
            return fs::path(std::wstring(buffer, length));
#elif defined(__APPLE__)
            char buffer[4096];
            uint32_t size = sizeof(buffer);
            if (_NSGetExecutablePath(buffer, &size) == 0) return fs::canonical(buffer);
            return {};
#else
            std::error_code ec;
            return fs::read_symlink("/proc/self/exe", ec);
#endif
        }
    }

    void goToExecutableFolder() {
        fs::path exe = executablePath();
        if (!exe.empty() && fs::exists(exe.parent_path() / "assets")) {
            fs::current_path(exe.parent_path());
        } else {
            warn("Could not find the assets folder next to the exe; using the current folder: " +
                 fs::current_path().string());
        }
    }

    AppConfig loadAppConfig(int argc, char** argv) {
        AppConfig config;
        std::string sceneFromCommandLine;

        // ---- 1) command line ----
        for (int i = 1; i < argc; ++i) {
            std::string arg = argv[i];
            if (arg == "--scene" && i + 1 < argc)       sceneFromCommandLine = argv[++i];
            else if (arg == "--frames" && i + 1 < argc) config.maxFrames = std::stoi(argv[++i]);
            else if (arg == "--no-gl-debug")            config.glDebug = false;
            else if (!arg.empty() && arg[0] != '-')     sceneFromCommandLine = arg;
            else warn("Unknown command-line option '" + arg + "' (ignored). Options: <scene.json>, --scene <path>, --frames <n>, --no-gl-debug");
        }
        // Make it absolute now, relative to the folder the user started the program from.
        if (!sceneFromCommandLine.empty()) sceneFromCommandLine = fs::absolute(sceneFromCommandLine).string();

        goToExecutableFolder();   // task 97: from here on, relative paths start at the exe folder

        // ---- 2) config/app.json (optional) ----
        const std::string configFile = "config/app.json";
        if (fs::exists(configFile)) {
            nlohmann::json data = loadJsonFile(configFile);
            config.scenePath = data.value("scene", config.scenePath);
            config.title     = data.value("title", config.title);
            config.width     = data.value("width", config.width);
            config.height    = data.value("height", config.height);
            config.glDebug   = data.value("glDebug", config.glDebug);
        }

        // The command line wins over the config file.
        if (!sceneFromCommandLine.empty()) config.scenePath = sceneFromCommandLine;

        std::printf("[config] scene: %s\n", config.scenePath.c_str());
        return config;
    }
}