#pragma once
// ---------------------------------------------------------------------------------------------
// errors.hpp  (Nour - task 71: clear error messages)
//
// One place for every "the user did something wrong" error: a missing file, broken JSON,
// an unknown asset/component type, a missing field. Each helper throws our::EngineError with
// a message that says WHAT went wrong, WHERE (file / asset name) and HOW to fix it.
// main() catches EngineError, prints the message and exits cleanly.
// ---------------------------------------------------------------------------------------------

#include <stdexcept>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

namespace our {

    // The single exception type used by the engine for user-facing errors.
    struct EngineError : std::runtime_error {
        using std::runtime_error::runtime_error;
    };

    // Throws EngineError with the given message.
    [[noreturn]] void fail(const std::string& message);

    // Reads a whole text file. If it is missing, the error names the file, what it was
    // needed for, and the current working directory (the usual cause of "file not found").
    std::string readTextFile(const std::string& path, const std::string& neededFor);

    // Reads and parses a JSON file. Bad JSON is reported with the line and column of the mistake.
    nlohmann::json loadJsonFile(const std::string& path);

    // "Unknown mesh type 'spher'. Known types: obj, plane, sphere"
    [[noreturn]] void failUnknownType(const std::string& kind, const std::string& name,
                                      const std::vector<std::string>& knownTypes);

    // Returns data[key] or throws "Missing field 'key' in <context>".
    const nlohmann::json& requireField(const nlohmann::json& data, const std::string& key,
                                       const std::string& context);

    // Prints a warning (not fatal) in the same style as the errors.
    void warn(const std::string& message);
}