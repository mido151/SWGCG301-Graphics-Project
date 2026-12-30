// ---------------------------------------------------------------------------------------------
// nour-lighting-demo.cpp  -  standalone test for Nour's Phase 3 tasks (N1 to N4)
//
// Rahma's lit material and lights in the renderer (R1, R2) may not be merged yet, so this small
// program sends the lit shader's uniforms BY HAND, with exactly the shared names. It proves that:
//   - lit.vert / lit.frag compile and light objects with Blinn-Phong              (N1)
//   - the five maps work: roughness, AO on ambient only, emission at the end      (N2)
//   - the generated texture maps and the rock / tree models load and look right   (N3, N4)
//   - every GPU object is freed at exit                                           (task 83)
//
// It reads assets/scenes/nour-lighting.json, which uses the SHARED scene format ("lit" materials,
// "Light" components), so Mohamed can copy parts of it into the game level later.
//
// Controls: 1 / 2 / 3 = directional / point / spot lights on or off, Space = pause the camera,
//           Esc = quit.
// ---------------------------------------------------------------------------------------------

#include <cmath>
#include <cstdio>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "../engine/app/app-config.hpp"
#include "../engine/asset-loader.hpp"
#include "../engine/common/errors.hpp"
#include "../engine/diagnostics/gl-debug.hpp"
#include "../engine/diagnostics/gpu-counter.hpp"
#include "../engine/ecs/transform.hpp"
#include "../engine/material/pipeline-state.hpp"
#include "../engine/mesh/mesh.hpp"
#include "../engine/shader/shader.hpp"
#include "../engine/sky/sky.hpp"
#include "../engine/texture/sampler.hpp"
#include "../engine/texture/texture2d.hpp"

using namespace our;

namespace {

    const int MAX_LIGHTS = 16;   // must match MAX_LIGHTS in lit.frag

    // The five maps, in texture-unit order 0..4, and the 1x1 texture used when a map is missing.
    const char* MAP_NAMES[5]    = {"albedo", "specular", "roughness", "ambientOcclusion", "emission"};
    const char* MAP_DEFAULTS[5] = {"default_white", "default_black", "default_white", "default_white", "default_black"};

    // A "lit" material from the scene file (what Rahma's LitMaterial will hold).
    struct LitMaterial {
        ShaderProgram* shader = nullptr;
        Sampler* sampler = nullptr;
        Texture2D* maps[5] = {};      // albedo, specular, roughness, ambientOcclusion, emission
        PipelineState pipelineState;
    };

    struct DemoObject {
        glm::mat4 model;
        Mesh* mesh = nullptr;
        const LitMaterial* material = nullptr;
    };

    struct DemoLight {
        int type = 0;                 // 0 directional, 1 point, 2 spot (same numbers as lit.frag)
        glm::vec3 position = {0, 0, 0};
        glm::vec3 direction = {0, 0, -1};
        glm::vec3 color = {1, 1, 1};
        glm::vec3 attenuation = {1, 0, 0};
        glm::vec2 coneAngles = {0, 0};   // radians
    };

    struct DemoScene {
        std::vector<std::unique_ptr<LitMaterial>> materials;
        std::vector<DemoObject> objects;
        std::vector<DemoLight> lights;
        glm::vec3 ambientLight = {0.05f, 0.05f, 0.1f};
    };

    // Reads "key": [x, y, z], or returns the fallback if the key is missing.
    glm::vec3 readVec3(const nlohmann::json& data, const char* key, glm::vec3 fallback) {
        if (!data.contains(key)) return fallback;
        const auto& v = data[key];
        return {v.at(0).get<float>(), v.at(1).get<float>(), v.at(2).get<float>()};
    }

    // A 1x1 texture of one color, for missing maps.
    Texture2D* makeSolidTexture(unsigned char r, unsigned char g, unsigned char b) {
        unsigned char pixel[4] = {r, g, b, 255};
        auto* texture = new Texture2D();
        texture->bind();
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
        glGenerateMipmap(GL_TEXTURE_2D);   // the default sampler uses mipmaps
        Texture2D::unbind();
        return texture;
    }

    LitMaterial* readLitMaterial(const nlohmann::json& data, const std::string& name) {
        const std::string context = "material '" + name + "'";
        if (data.value("type", "") != "lit") fail(context + ": this demo only draws \"type\": \"lit\" materials.");

        auto* material = new LitMaterial();
        material->shader = AssetLoader<ShaderProgram>::get(requireField(data, "shader", context).get<std::string>());
        if (data.contains("sampler")) material->sampler = AssetLoader<Sampler>::get(data["sampler"].get<std::string>());
        for (int i = 0; i < 5; ++i) {
            // A missing map uses the 1x1 default: white for albedo/roughness/AO, black for specular/emission.
            std::string textureName = data.value(MAP_NAMES[i], MAP_DEFAULTS[i]);
            material->maps[i] = AssetLoader<Texture2D>::get(textureName);
        }
        if (data.contains("pipelineState")) material->pipelineState.deserialize(data["pipelineState"], context);
        return material;
    }

    DemoLight readLight(const nlohmann::json& data, const glm::mat4& model, const std::string& entityName) {
        DemoLight light;
        const std::string type = data.value("lightType", "point");
        if (type == "directional") light.type = 0;
        else if (type == "point")  light.type = 1;
        else if (type == "spot")   light.type = 2;
        else fail("Unknown light type '" + type + "' in entity '" + entityName + "'. Known light types: directional, point, spot");

        light.color = readVec3(data, "color", {1, 1, 1});
        light.attenuation = readVec3(data, "attenuation", {1, 0, 0});
        glm::vec2 degrees = {15, 30};
        if (data.contains("coneAngles")) degrees = {data["coneAngles"].at(0).get<float>(), data["coneAngles"].at(1).get<float>()};
        light.coneAngles = glm::radians(degrees);   // the scene file uses degrees, the shader radians

        // Shared rule: position and direction come from the entity; the direction is its local -Z.
        light.position = glm::vec3(model * glm::vec4(0, 0, 0, 1));                 // w = 1: a point
        light.direction = glm::normalize(glm::vec3(model * glm::vec4(0, 0, -1, 0)));   // w = 0: a direction
        return light;
    }

    void readScene(const nlohmann::json& scene, DemoScene& out) {
        if (scene.contains("renderer")) out.ambientLight = readVec3(scene["renderer"], "ambientLight", out.ambientLight);

        // Materials by name, so objects can point at them.
        std::map<std::string, LitMaterial*> byName;
        const auto& assets = requireField(scene, "assets", "the scene");
        if (assets.contains("materials")) {
            for (auto& [name, data] : assets["materials"].items()) {
                out.materials.emplace_back(readLitMaterial(data, name));
                byName[name] = out.materials.back().get();
            }
        }

        for (const auto& entity : requireField(scene, "world", "the scene")) {
            const std::string name = entity.value("name", "(no name)");
            if (entity.contains("children")) warn("entity '" + name + "': children are ignored by this demo.");
            Transform transform;
            transform.deserialize(entity);
            glm::mat4 model = transform.toMat4();

            for (const auto& component : entity.value("components", nlohmann::json::array())) {
                const std::string type = component.value("type", "");
                if (type == "Mesh Renderer") {
                    const std::string materialName = requireField(component, "material", "entity '" + name + "'").get<std::string>();
                    if (!byName.count(materialName)) fail("entity '" + name + "' uses unknown material '" + materialName + "'.");
                    out.objects.push_back({model, AssetLoader<Mesh>::get(component["mesh"].get<std::string>()), byName[materialName]});
                } else if (type == "Light") {
                    out.lights.push_back(readLight(component, model, name));
                }
            }
        }
        if (out.lights.size() > MAX_LIGHTS) warn("More than 16 lights: only the first 16 are used.");
    }

    // Sends every uniform of lit.vert / lit.frag, binds the five maps and draws (what R2 will do).
    void drawLitObject(const DemoObject& object, const std::vector<DemoLight>& lights, const glm::vec3& ambientLight,
                       const glm::mat4& viewProjection, const glm::vec3& cameraPosition) {
        const LitMaterial& material = *object.material;
        ShaderProgram* shader = material.shader;
        material.pipelineState.setup();
        shader->use();

        // Matrices. Normals need the inverse transpose, so a stretched object keeps correct normals.
        shader->set("transform", viewProjection * object.model);
        shader->set("objectToWorld", object.model);
        shader->set("objectToWorldInvTranspose", glm::transpose(glm::inverse(object.model)));
        shader->set("cameraPosition", cameraPosition);
        shader->set("ambientLight", ambientLight);

        // Lights: lights[i].type, .position, ... (the uniform name is built as text).
        int count = (int)lights.size() < MAX_LIGHTS ? (int)lights.size() : MAX_LIGHTS;
        shader->set("lightCount", count);
        for (int i = 0; i < count; ++i) {
            const std::string prefix = "lights[" + std::to_string(i) + "].";
            shader->set(prefix + "type", lights[i].type);
            shader->set(prefix + "position", lights[i].position);
            shader->set(prefix + "direction", lights[i].direction);
            shader->set(prefix + "color", lights[i].color);
            shader->set(prefix + "attenuation", lights[i].attenuation);
            shader->set(prefix + "coneAngles", lights[i].coneAngles);
        }

        // Five maps on texture units 0..4. The same sampler is bound on every unit.
        for (int unit = 0; unit < 5; ++unit) {
            glActiveTexture(GL_TEXTURE0 + unit);
            material.maps[unit]->bind();
            if (material.sampler) material.sampler->bind(unit); else Sampler::unbind(unit);
            shader->set(std::string("material.") + MAP_NAMES[unit], unit);
        }
        glActiveTexture(GL_TEXTURE0);

        object.mesh->draw();
    }

    void runDemo(GLFWwindow* window, const AppConfig& config) {
        // ---- load ----
        nlohmann::json scene = loadJsonFile(config.scenePath);
        nlohmann::json assets = requireField(scene, "assets", "scene '" + config.scenePath + "'");
        // The engine's material factory does not know "lit" yet (Rahma's R1), so the engine loads
        // everything EXCEPT the materials, and this demo reads the materials itself.
        assets.erase("materials");
        deserializeAllAssets(assets);
        AssetLoader<Texture2D>::add("default_white", makeSolidTexture(255, 255, 255));
        AssetLoader<Texture2D>::add("default_black", makeSolidTexture(0, 0, 0));

        DemoScene demo;
        readScene(scene, demo);
        std::unique_ptr<SkyRenderer> sky;
        if (scene.contains("renderer") && scene["renderer"].contains("sky"))
            sky = std::make_unique<SkyRenderer>(scene["renderer"]["sky"]);

        std::printf("[scene] loaded '%s': %zu objects, %zu lights. ", config.scenePath.c_str(), demo.objects.size(), demo.lights.size());
        GPUCounter::print();

        // ---- loop ----
        bool lightTypeOn[3] = {true, true, true};      // directional, point, spot
        bool keyWasDown[3] = {false, false, false};
        bool paused = false, spaceWasDown = false;
        float cameraAngle = 0.0f;   // start on +X: no tree between the camera and the crystals
        double lastTime = glfwGetTime();
        int frame = 0;

        while (!glfwWindowShouldClose(window)) {
            glfwPollEvents();
            double now = glfwGetTime();
            float dt = float(now - lastTime);
            lastTime = now;

            // --- input (react once per key press) ---
            if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS) glfwSetWindowShouldClose(window, true);
            for (int t = 0; t < 3; ++t) {
                bool down = glfwGetKey(window, GLFW_KEY_1 + t) == GLFW_PRESS;
                if (down && !keyWasDown[t]) {
                    lightTypeOn[t] = !lightTypeOn[t];
                    std::string title = std::string("Nour lighting demo - 1 moon: ") + (lightTypeOn[0] ? "on" : "off") +
                                        ", 2 point: " + (lightTypeOn[1] ? "on" : "off") +
                                        ", 3 spot: " + (lightTypeOn[2] ? "on" : "off");
                    glfwSetWindowTitle(window, title.c_str());
                }
                keyWasDown[t] = down;
            }
            bool spaceDown = glfwGetKey(window, GLFW_KEY_SPACE) == GLFW_PRESS;
            if (spaceDown && !spaceWasDown) paused = !paused;
            spaceWasDown = spaceDown;
            if (!paused) cameraAngle += 0.2f * dt;

            // Only the lights whose type is switched on are sent to the shader.
            std::vector<DemoLight> activeLights;
            for (const DemoLight& light : demo.lights)
                if (lightTypeOn[light.type]) activeLights.push_back(light);

            // --- camera: slowly orbits the island ---
            int width = 0, height = 0;
            glfwGetFramebufferSize(window, &width, &height);
            if (width == 0 || height == 0) continue;   // minimized
            glViewport(0, 0, width, height);
            glm::vec3 eye = {9.0f * std::cos(cameraAngle), 3.0f, 9.0f * std::sin(cameraAngle)};
            glm::mat4 view = glm::lookAt(eye, glm::vec3(0, 0.8f, 0), glm::vec3(0, 1, 0));
            glm::mat4 projection = glm::perspective(glm::radians(60.0f), float(width) / height, 0.1f, 100.0f);
            glm::mat4 viewProjection = projection * view;

            glClearColor(0, 0, 0, 1);
            glDepthMask(GL_TRUE);   // glClear respects the depth mask, so make sure it is on
            glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

            // --- opaque objects, then the sky (as in the forward renderer) ---
            for (const DemoObject& object : demo.objects)
                drawLitObject(object, activeLights, demo.ambientLight, viewProjection, eye);
            if (sky) sky->draw(view, projection, eye);

            glfwSwapBuffers(window);
            if (config.maxFrames > 0 && ++frame >= config.maxFrames) break;
        }
        // sky and demo (materials) are destroyed here; main() then frees the assets.
    }

    // True if the user typed a scene file on the command line (then it wins over our default).
    bool sceneGivenOnCommandLine(int argc, char** argv) {
        for (int i = 1; i < argc; ++i) {
            std::string arg = argv[i];
            if (arg == "--scene") return true;
            if (arg == "--frames") { ++i; continue; }   // skip the number after --frames
            if (!arg.empty() && arg[0] != '-') return true;
        }
        return false;
    }
}

int main(int argc, char** argv) {
    std::setvbuf(stdout, nullptr, _IONBF, 0);   // keep [error] lines in order with the others

    AppConfig config;
    try {
        config = loadAppConfig(argc, argv);   // also moves to the exe folder (task 97)
    } catch (const EngineError& e) {
        std::fprintf(stderr, "[error] %s\n", e.what());
        return 1;
    }
    // config/app.json names the game's scene; this demo has its own default.
    if (!sceneGivenOnCommandLine(argc, argv)) {
        config.scenePath = "assets/scenes/nour-lighting.json";
        std::printf("[config] lighting demo scene: %s\n", config.scenePath.c_str());
    }

    if (!glfwInit()) { std::fprintf(stderr, "[error] Failed to initialize GLFW\n"); return 1; }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
    glfwWindowHint(GLFW_OPENGL_DEBUG_CONTEXT, config.glDebug ? GLFW_TRUE : GLFW_FALSE);

    GLFWwindow* window = glfwCreateWindow(config.width, config.height, "Nour lighting demo - 1 moon, 2 point, 3 spot", nullptr, nullptr);
    if (!window) { std::fprintf(stderr, "[error] Failed to create the window (OpenGL 3.3 needed)\n"); glfwTerminate(); return 1; }
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);
    if (!gladLoadGL(glfwGetProcAddress)) { std::fprintf(stderr, "[error] Failed to load OpenGL\n"); glfwTerminate(); return 1; }
    if (config.glDebug) enableGLDebugOutput();

    int exitCode = 0;
    try {
        runDemo(window, config);
    } catch (const EngineError& e) {
        std::fprintf(stderr, "[error] %s\n", e.what());
        exitCode = 1;
    } catch (const nlohmann::json::exception& e) {
        std::fprintf(stderr, "[error] A value in the scene file has the wrong type: %s\n", e.what());
        exitCode = 1;
    }

    // Free every GPU asset while the OpenGL context still exists, then check for leaks.
    clearAllAssets();
    if (!GPUCounter::report()) exitCode = exitCode ? exitCode : 2;

    glfwDestroyWindow(window);
    glfwTerminate();
    return exitCode;
}
