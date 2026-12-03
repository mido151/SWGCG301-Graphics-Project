#include "errors.hpp"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace our {

    void fail(const std::string& message) {
        throw EngineError(message);
    }

    void warn(const std::string& message) {
        std::fprintf(stderr, "[warning] %s\n", message.c_str());
    }

    std::string readTextFile(const std::string& path, const std::string& neededFor) {
        std::ifstream file(path, std::ios::binary);
        if (!file) {
            fail("Missing file: '" + path + "' (needed for " + neededFor + ").\n"
                 "  Working directory is: " + std::filesystem::current_path().string() + "\n"
                 "  Check the path in the scene file and that the assets folder was copied next to the exe.");
        }
        std::stringstream buffer;
        buffer << file.rdbuf();
        return buffer.str();
    }

    nlohmann::json loadJsonFile(const std::string& path) {
        const std::string text = readTextFile(path, "the scene / config file");
        try {
            return nlohmann::json::parse(text);
        } catch (const nlohmann::json::parse_error& e) {
            // e.byte is the 1-based byte position of the mistake. Turn it into line:column,
            // which is what you see in Visual Studio.
            size_t line = 1, column = 1;
            for (size_t i = 0; i + 1 < e.byte && i < text.size(); ++i) {
                if (text[i] == '\n') { ++line; column = 1; } else { ++column; }
            }
            fail("Bad JSON in '" + path + "' at line " + std::to_string(line) +
                 ", column " + std::to_string(column) + ".\n"
                 "  Common causes: a missing comma, a trailing comma, or a missing quote.\n"
                 "  Parser said: " + e.what());
        }
    }

    void failUnknownType(const std::string& kind, const std::string& name,
                         const std::vector<std::string>& knownTypes) {
        std::string list;
        for (size_t i = 0; i < knownTypes.size(); ++i) {
            list += (i ? ", " : "") + knownTypes[i];
        }
        fail("Unknown " + kind + " '" + name + "'. Known " + kind + "s: " + list);
    }

    const nlohmann::json& requireField(const nlohmann::json& data, const std::string& key,
                                       const std::string& context) {
        if (!data.is_object() || !data.contains(key)) {
            fail("Missing field '" + key + "' in " + context + ".");
        }
        return data.at(key);
    }
}