// ---------------------------------------------------------------------------------------------
// renderer-test.cpp  (Rahma - tests for pipeline state, materials and the forward renderer)
//
//   Task 78: every pipeline state option is read from JSON correctly and setup() really puts it
//            into OpenGL (checked with glGet...), including resetting what the previous object set.
//   Task 79: transparent objects are sorted far -> near in WORLD space, opaque near -> far, and
//            two overlapping transparent planes produce the right pixel color.
//   Phase 3: directional, point and spot lights on one object, the maps of the lit material, and
//            a bot that plays the real level to the end.
//   Also:    material factory errors, clears after masks were turned off (task 48), a scene
//            with no camera (task 47), the aspect ratio after a resize (task 47).
//
// It opens a HIDDEN window (an OpenGL context is needed) and renders into its own offscreen
// framebuffer, so nothing appears on screen. Prints PASS/FAIL per check, returns 0 only if all pass.
// Run it after changing engine/material/ or engine/renderer/.
// ---------------------------------------------------------------------------------------------

#include <cmath>
#include <chrono>
#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <limits>
#include <string>
#include <vector>

#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <nlohmann/json.hpp>

#include "../engine/app/app-config.hpp"
#include "../engine/app/application.hpp"
#include "../engine/asset-loader.hpp"
#include "../engine/common/errors.hpp"
#include "../engine/components/camera.hpp"
#include "../engine/components/collectible.hpp"
#include "../engine/components/free-camera-controller.hpp"
#include "../engine/components/light.hpp"
#include "../engine/diagnostics/gpu-counter.hpp"
#include "../engine/components/mesh-renderer.hpp"
#include "../engine/ecs/component-factory.hpp"
#include "../engine/ecs/world.hpp"
#include "../engine/material/material.hpp"
#include "../engine/material/pipeline-state.hpp"
#include "../engine/mesh/mesh.hpp"
#include "../engine/mesh/mesh-utils.hpp"
#include "../engine/renderer/forward-renderer.hpp"
#include "../engine/shader/shader.hpp"
#include "../engine/systems/collision-system.hpp"
#include "../engine/systems/game-system.hpp"
#include "../engine/texture/sampler.hpp"
#include "../engine/texture/texture2d.hpp"
#include "../Rendering/Framebuffer.h"

using namespace our;
using json = nlohmann::json;

static int failures = 0;
static void check(bool condition, const std::string& what) {
    std::printf("[%s] %s\n", condition ? "PASS" : "FAIL", what.c_str());
    if (!condition) ++failures;
}

// True if `code` throws an EngineError whose message contains `expected`.
template<typename F>
static bool throwsWith(F code, const std::string& expected) {
    try { code(); } catch (const EngineError& e) { return std::string(e.what()).find(expected) != std::string::npos; }
    return false;
}

static GLint getInt(GLenum e) { GLint v = 0; glGetIntegerv(e, &v); return v; }
static bool getBool(GLenum e) { GLboolean v = GL_FALSE; glGetBooleanv(e, &v); return v == GL_TRUE; }

// ---- an offscreen framebuffer to render into and read pixels back from ----
struct Offscreen {
    GLuint fbo = 0, color = 0, depth = 0;
    glm::ivec2 size;
    explicit Offscreen(glm::ivec2 s) : size(s) {
        glGenFramebuffers(1, &fbo);
        glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        glGenRenderbuffers(1, &color);
        glBindRenderbuffer(GL_RENDERBUFFER, color);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_RGBA8, size.x, size.y);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, color);
        glGenRenderbuffers(1, &depth);
        glBindRenderbuffer(GL_RENDERBUFFER, depth);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, size.x, size.y);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, depth);
    }
    ~Offscreen() {
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glDeleteFramebuffers(1, &fbo);
        glDeleteRenderbuffers(1, &color);
        glDeleteRenderbuffers(1, &depth);
    }
    glm::ivec4 pixel(int x, int y) const {
        unsigned char p[4] = {0, 0, 0, 0};
        glBindFramebuffer(GL_READ_FRAMEBUFFER, fbo);
        glReadPixels(x, y, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, p);
        return {p[0], p[1], p[2], p[3]};
    }
    glm::ivec4 center() const { return pixel(size.x / 2, size.y / 2); }
};

static bool closeColor(glm::ivec4 a, glm::ivec3 b, int tolerance = 3) {
    return std::abs(a.r - b.r) <= tolerance && std::abs(a.g - b.g) <= tolerance && std::abs(a.b - b.b) <= tolerance;
}
static std::string str(glm::ivec4 c) {
    return "(" + std::to_string(c.r) + ", " + std::to_string(c.g) + ", " + std::to_string(c.b) + ")";
}

// Loads a scene (assets + world) like the Application does, then lets the renderer read it.
static void loadScene(const json& scene, World& world, ForwardRenderer& renderer, Application& app) {
    world.clear();
    clearAllAssets();
    deserializeAllAssets(scene["assets"]);
    if (scene.contains("world")) world.deserialize(scene["world"]);
    renderer.onSceneLoaded(app, scene);
}

// ============================================================================ task 78 (no GL)

static void testPipelineStateJson() {
    std::printf("\n---- task 78: pipeline state from JSON ----\n");
    PipelineState defaults;
    check(!defaults.faceCulling.enabled && !defaults.depthTesting.enabled && !defaults.blending.enabled &&
          defaults.depthMask && defaults.colorMask == glm::bvec4(true),
          "defaults match OpenGL: culling, depth test and blending off; masks on");

    PipelineState s;
    s.deserialize(json::parse(R"({
        "faceCulling":  { "enabled": true, "culledFace": "GL_FRONT", "frontFace": "GL_CW" },
        "depthTesting": { "enabled": true, "function": "GL_GREATER" },
        "blending": { "enabled": true, "equation": "GL_FUNC_REVERSE_SUBTRACT",
                      "sourceFactor": "GL_CONSTANT_ALPHA", "destinationFactor": "GL_ONE_MINUS_CONSTANT_ALPHA",
                      "constantColor": [0.1, 0.2, 0.3, 0.4] },
        "colorMask": [true, false, true, false],
        "depthMask": false
    })"));
    check(s.faceCulling.enabled && s.faceCulling.culledFace == GL_FRONT && s.faceCulling.frontFace == GL_CW, "faceCulling fields read");
    check(s.depthTesting.enabled && s.depthTesting.function == GL_GREATER, "depthTesting fields read");
    check(s.blending.enabled && s.blending.equation == GL_FUNC_REVERSE_SUBTRACT &&
          s.blending.sourceFactor == GL_CONSTANT_ALPHA && s.blending.destinationFactor == GL_ONE_MINUS_CONSTANT_ALPHA &&
          glm::length(s.blending.constantColor - glm::vec4(0.1f, 0.2f, 0.3f, 0.4f)) < 1e-5f, "blending fields read");
    check(s.colorMask == glm::bvec4(true, false, true, false) && !s.depthMask, "colorMask and depthMask read");

    PipelineState partial;
    partial.deserialize(json::parse(R"({ "blending": { "enabled": true } })"));
    check(partial.blending.enabled && partial.blending.sourceFactor == GL_SRC_ALPHA &&
          partial.blending.destinationFactor == GL_ONE_MINUS_SRC_ALPHA && !partial.depthTesting.enabled,
          "missing fields keep their defaults");

    // Every enum name the scene file may use, per field.
    const char* depthFunctions[] = {"GL_NEVER", "GL_LESS", "GL_EQUAL", "GL_LEQUAL", "GL_GREATER", "GL_NOTEQUAL", "GL_GEQUAL", "GL_ALWAYS"};
    bool allDepth = true;
    for (const char* f : depthFunctions) {
        PipelineState p; p.deserialize(json{{"depthTesting", {{"function", f}}}});
        allDepth = allDepth && p.depthTesting.function == parseGLEnum(json(f), "function", "test");
    }
    check(allDepth, "all 8 depth functions are accepted");

    check(throwsWith([] { PipelineState p; p.deserialize(json::parse(R"({ "faceCulling": { "culledFace": "GL_BAK" } })"), "material 'x'"); },
                     "Unknown value 'GL_BAK' for \"culledFace\" in material 'x'"),
          "a typo in an enum gives a clear error naming the field and material");
    check(throwsWith([] { PipelineState p; p.deserialize(json::parse(R"({ "depthMask": "no" })")); }, "must be true or false"),
          "depthMask must be a boolean");
    check(throwsWith([] { PipelineState p; p.deserialize(json::parse(R"({ "colorMask": [true, true, true] })")); }, "4 booleans"),
          "colorMask must be 4 booleans");
    check(throwsWith([] { PipelineState p; p.deserialize(json::parse(R"({ "blending": { "constantColor": [1, 1] } })")); }, "constantColor"),
          "constantColor must be 4 numbers");
}

// ============================================================================ task 78 (GL)

static void testPipelineStateSetup() {
    std::printf("\n---- task 78: PipelineState::setup() really sets OpenGL ----\n");
    PipelineState s;
    s.faceCulling = {true, GL_FRONT, GL_CW};
    s.depthTesting = {true, GL_GREATER};
    s.blending.enabled = true;
    s.blending.equation = GL_MAX;
    s.blending.sourceFactor = GL_ONE;
    s.blending.destinationFactor = GL_DST_COLOR;
    s.blending.constantColor = {0.25f, 0.5f, 0.75f, 1.0f};
    s.colorMask = {false, true, false, true};
    s.depthMask = false;
    s.setup();

    check(glIsEnabled(GL_CULL_FACE) && getInt(GL_CULL_FACE_MODE) == GL_FRONT && getInt(GL_FRONT_FACE) == GL_CW, "face culling applied");
    check(glIsEnabled(GL_DEPTH_TEST) && getInt(GL_DEPTH_FUNC) == GL_GREATER, "depth test applied");
    GLfloat constant[4];
    glGetFloatv(GL_BLEND_COLOR, constant);
    check(glIsEnabled(GL_BLEND) && getInt(GL_BLEND_EQUATION_RGB) == GL_MAX && getInt(GL_BLEND_SRC_RGB) == GL_ONE &&
          getInt(GL_BLEND_DST_RGB) == GL_DST_COLOR && std::abs(constant[2] - 0.75f) < 1e-3f, "blending applied");
    GLboolean mask[4];
    glGetBooleanv(GL_COLOR_WRITEMASK, mask);
    check(!mask[0] && mask[1] && !mask[2] && mask[3] && !getBool(GL_DEPTH_WRITEMASK), "color and depth masks applied");

    // The next object with a default state must not inherit anything from the one before.
    PipelineState().setup();
    glGetBooleanv(GL_COLOR_WRITEMASK, mask);
    check(!glIsEnabled(GL_CULL_FACE) && !glIsEnabled(GL_DEPTH_TEST) && !glIsEnabled(GL_BLEND) &&
          mask[0] && mask[1] && mask[2] && mask[3] && getBool(GL_DEPTH_WRITEMASK) &&
          getInt(GL_FRONT_FACE) == GL_CCW && getInt(GL_CULL_FACE_MODE) == GL_BACK,
          "a default state resets everything the previous state changed");
}

// ============================================================================ materials (tasks 32-35)

static void testMeshTangentData() {
    std::printf("\n---- task 101: OBJ vertex attributes and tangent frames ----\n");
    const auto cube = mesh_utils::loadOBJData("assets/models/cube.obj");
    check(!cube.vertices.empty() && !cube.elements.empty(), "existing cube OBJ loads CPU vertex and index data");
    int normalCount = 0, uvCount = 0, validTangentCount = 0;
    bool tangentValuesFinite = true;
    bool tangentFramesValid = true;
    for (const Vertex& vertex : cube.vertices) {
        if (glm::dot(vertex.normal, vertex.normal) > 0.5f) ++normalCount;
        if (glm::dot(vertex.texCoord, vertex.texCoord) > 1e-6f) ++uvCount;
        const glm::vec3 tangent(vertex.tangent);
        tangentValuesFinite = tangentValuesFinite && std::isfinite(tangent.x) && std::isfinite(tangent.y) &&
                              std::isfinite(tangent.z) && std::isfinite(vertex.tangent.w);
        if (vertex.tangent.w != 0.0f) {
            ++validTangentCount;
            const float normalLength = glm::length(vertex.normal);
            tangentFramesValid = tangentFramesValid && std::abs(glm::length(tangent) - 1.0f) < 1e-4f &&
                std::abs(glm::dot(glm::normalize(vertex.normal), tangent)) < 1e-4f &&
                (vertex.tangent.w == -1.0f || vertex.tangent.w == 1.0f) && normalLength > 0.0f;
        }
    }
    check(normalCount == static_cast<int>(cube.vertices.size()), "OBJ importer preserves available vertex normals");
    check(uvCount > 0, "OBJ importer preserves available texture coordinates");
    check(validTangentCount > 0 && tangentValuesFinite && tangentFramesValid,
          "generated cube tangents are finite, normalized, perpendicular and carry handedness");

    const auto crystal = mesh_utils::loadOBJData("assets/models/crystal.obj");
    check(!crystal.vertices.empty() && !crystal.elements.empty() &&
          std::all_of(crystal.vertices.begin(), crystal.vertices.end(), [](const Vertex& v) {
              return std::isfinite(v.position.x) && std::isfinite(v.position.y) && std::isfinite(v.position.z) &&
                     std::isfinite(v.texCoord.x) && std::isfinite(v.texCoord.y) &&
                     std::isfinite(v.normal.x) && std::isfinite(v.normal.y) && std::isfinite(v.normal.z) &&
                     std::isfinite(v.tangent.x) && std::isfinite(v.tangent.y) && std::isfinite(v.tangent.z) &&
                     std::isfinite(v.tangent.w);
          }),
          "existing crystal OBJ attributes and tangent fallbacks remain finite");

    const auto uniqueSuffix = std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
    const std::filesystem::path fixtureDirectory = std::filesystem::temp_directory_path() /
        ("swgcg_task101_" + uniqueSuffix);
    std::error_code filesystemError;
    std::filesystem::create_directories(fixtureDirectory, filesystemError);
    if (filesystemError) {
        check(false, "temporary OBJ fixtures can be created");
        return;
    }
    const auto writeFixture = [&](const char* name, const char* data) {
        std::ofstream file(fixtureDirectory / name, std::ios::binary);
        file << data;
        return file.good();
    };
    const char* baseVertices =
        "v 0 0 0\n"
        "v 1 0 0\n"
        "v 0 1 0\n"
        "vn 0 0 1\n";
    const std::string validOBJ = std::string(baseVertices) +
        "vt 0 0\nvt 1 0\nvt 0 1\n"
        "f 1/1/1 2/2/1 3/3/1\n";
    const std::string missingUVOBJ = std::string(baseVertices) + "f 1//1 2//1 3//1\n";
    const std::string degenerateUVOBJ = std::string(baseVertices) +
        "vt 0 0\nvt 0 0\nvt 0 0\n"
        "f 1/1/1 2/2/1 3/3/1\n";
    const std::string missingNormalOBJ =
        "v 0 0 0\nv 1 0 0\nv 0 1 0\n"
        "vt 0 0\nvt 1 0\nvt 0 1\n"
        "f 1/1 2/2 3/3\n";
    const bool fixturesWritten = writeFixture("valid.obj", validOBJ.c_str()) &&
        writeFixture("missing_uv.obj", missingUVOBJ.c_str()) &&
        writeFixture("degenerate_uv.obj", degenerateUVOBJ.c_str()) &&
        writeFixture("missing_normal.obj", missingNormalOBJ.c_str());
    check(fixturesWritten, "valid, missing-UV, degenerate-UV and missing-normal OBJ fixtures are written");
    if (fixturesWritten) {
        const auto valid = mesh_utils::loadOBJData((fixtureDirectory / "valid.obj").string());
        check(valid.vertices.size() == 3 && std::abs(valid.vertices[0].tangent.x - 1.0f) < 1e-5f &&
              std::abs(valid.vertices[0].tangent.y) < 1e-5f && std::abs(valid.vertices[0].tangent.z) < 1e-5f &&
              valid.vertices[0].tangent.w == 1.0f,
              "valid UV triangle generates the expected positive-X tangent and handedness");

        const auto hasZeroTangents = [](const mesh_utils::OBJMeshData& data) {
            return !data.vertices.empty() && std::all_of(data.vertices.begin(), data.vertices.end(), [](const Vertex& v) {
                return v.tangent == glm::vec4(0.0f) && std::isfinite(v.tangent.x) && std::isfinite(v.tangent.y) &&
                       std::isfinite(v.tangent.z) && std::isfinite(v.tangent.w);
            });
        };
        check(hasZeroTangents(mesh_utils::loadOBJData((fixtureDirectory / "missing_uv.obj").string())),
              "missing UV coordinates use the documented zero tangent fallback");
        check(hasZeroTangents(mesh_utils::loadOBJData((fixtureDirectory / "degenerate_uv.obj").string())),
              "degenerate UV triangles avoid division by zero and use the zero tangent fallback");
        check(hasZeroTangents(mesh_utils::loadOBJData((fixtureDirectory / "missing_normal.obj").string())),
              "missing normals do not produce an invented tangent frame");
    }
    std::filesystem::remove_all(fixtureDirectory, filesystemError);

    if (!cube.vertices.empty() && !cube.elements.empty()) {
        Mesh gpuMesh(cube.vertices, cube.elements);
        glBindVertexArray(gpuMesh.getVertexArrayId());
        GLint enabled = 0, size = 0, type = 0, stride = 0;
        for (GLuint location = attrib::POSITION; location <= attrib::TANGENT; ++location) {
            glGetVertexAttribiv(location, GL_VERTEX_ATTRIB_ARRAY_ENABLED, &enabled);
            glGetVertexAttribiv(location, GL_VERTEX_ATTRIB_ARRAY_SIZE, &size);
            glGetVertexAttribiv(location, GL_VERTEX_ATTRIB_ARRAY_TYPE, &type);
            glGetVertexAttribiv(location, GL_VERTEX_ATTRIB_ARRAY_STRIDE, &stride);
            const GLint expectedSize = location == attrib::COLOR ? 4 :
                                       location == attrib::TEX_COORD ? 2 :
                                       location == attrib::TANGENT ? 4 : 3;
            const GLint expectedType = location == attrib::COLOR ? GL_UNSIGNED_BYTE : GL_FLOAT;
            check(enabled == GL_TRUE && size == expectedSize && type == expectedType &&
                  stride == static_cast<GLint>(sizeof(Vertex)),
                  "VAO enables the vertex attribute layout at location " + std::to_string(location));
        }
        void* tangentOffset = nullptr;
        glGetVertexAttribPointerv(attrib::TANGENT, GL_VERTEX_ATTRIB_ARRAY_POINTER, &tangentOffset);
        check(tangentOffset == reinterpret_cast<void*>(offsetof(Vertex, tangent)),
              "tangent attribute points at the tangent member in the interleaved vertex buffer");
        glBindVertexArray(0);
    }
}

static const json SHADERS = json::parse(R"({
    "tinted":   { "vs": "assets/shaders/tinted.vert",   "fs": "assets/shaders/tinted.frag" },
    "textured": { "vs": "assets/shaders/textured.vert", "fs": "assets/shaders/textured.frag" }
})");

class ProbeUniformMaterial final : public Material {
public:
    glm::vec4 probeTint{0.25f, 0.5f, 0.75f, 1.0f};

    void setup() const override {
        Material::setup();
        shader->set("tint", probeTint);
    }
};

static void testMaterials() {
    std::printf("\n---- tasks 32-35: materials ----\n");
    clearAllAssets();
    json assets = {
        {"shaders", SHADERS},
        {"textures", {{"checker", "assets/textures/checker.png"}}},
        {"samplers", {{"default", {{"MIN_FILTER", "GL_LINEAR"}}}}},
        {"materials", json::parse(R"({
            "red":   { "type": "tinted", "shader": "tinted", "tint": [1, 0, 0, 1] },
            "glass": { "type": "textured", "shader": "textured", "texture": "checker", "sampler": "default",
                       "alphaThreshold": 0.5, "transparent": true,
                       "pipelineState": { "blending": { "enabled": true }, "depthMask": false } }
        })")}};
    deserializeAllAssets(assets);

    auto* red = dynamic_cast<TintedMaterial*>(AssetLoader<Material>::get("red"));
    check(red && !dynamic_cast<TexturedMaterial*>(red) && red->tint == glm::vec4(1, 0, 0, 1) && !red->transparent,
          "\"tinted\" creates a TintedMaterial with its tint");
    if (red) {
        Material* materialInterface = red;
        materialInterface->setup();
        GLfloat uploadedTint[4] = {};
        glGetUniformfv(red->shader->getOpenGLName(), red->shader->getUniformLocation("tint"), uploadedTint);
        check(uploadedTint[0] == 1.0f && uploadedTint[1] == 0.0f && uploadedTint[2] == 0.0f &&
              uploadedTint[3] == 1.0f,
              "TintedMaterial supplies its shader uniform through the polymorphic Material setup interface");

        ProbeUniformMaterial probe;
        probe.shader = red->shader;
        Material* extensibleInterface = &probe;
        extensibleInterface->setup();
        glGetUniformfv(red->shader->getOpenGLName(), red->shader->getUniformLocation("tint"), uploadedTint);
        check(std::abs(uploadedTint[0] - probe.probeTint.r) < 1e-6f &&
              std::abs(uploadedTint[1] - probe.probeTint.g) < 1e-6f &&
              std::abs(uploadedTint[2] - probe.probeTint.b) < 1e-6f &&
              std::abs(uploadedTint[3] - probe.probeTint.a) < 1e-6f,
              "a future Material subclass can provide its own shader uniforms without renderer changes");
    }
    auto* glass = dynamic_cast<TexturedMaterial*>(AssetLoader<Material>::get("glass"));
    check(glass && glass->texture == AssetLoader<Texture2D>::get("checker") && glass->sampler == AssetLoader<Sampler>::get("default") &&
          glass->alphaThreshold == 0.5f && glass->transparent && glass->pipelineState.blending.enabled && !glass->pipelineState.depthMask,
          "\"textured\" creates a TexturedMaterial with texture, sampler, alphaThreshold, transparent, pipeline state");

    Material* glassInterface = glass;
    glassInterface->setup();
    GLint unit0 = 0;
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &unit0);
    GLint textureUnit = -1;
    GLfloat alphaThreshold = -1.0f;
    glGetUniformiv(glass->shader->getOpenGLName(), glass->shader->getUniformLocation("tex"), &textureUnit);
    glGetUniformfv(glass->shader->getOpenGLName(), glass->shader->getUniformLocation("alphaThreshold"), &alphaThreshold);
    check(getInt(GL_CURRENT_PROGRAM) == GLint(glass->shader->getOpenGLName()) &&
          unit0 == GLint(glass->texture->getOpenGLName()) && textureUnit == 0 && alphaThreshold == 0.5f &&
          glIsEnabled(GL_BLEND),
          "TexturedMaterial supplies texture, sampler and alpha uniforms through Material setup");

    check(throwsWith([] { delete deserializeMaterial(json::parse(R"({ "type": "metal", "shader": "tinted" })"), "m"); },
                     "Unknown material type 'metal' in material 'm'. Known types: lit, textured, tinted"),
          "an unknown material type lists the known types");
    check(throwsWith([] { delete deserializeMaterial(json::parse(R"({ "type": "tinted", "shader": "nope" })"), "m"); },
                     "The shader 'nope' was not found"),
          "a material pointing at a missing shader gives a clear error");
    check(throwsWith([] { delete deserializeMaterial(json::parse(R"({ "shader": "tinted" })"), "m"); }, "Missing field 'type'"),
          "a material without \"type\" gives a clear error");
    check(throwsWith([] { delete deserializeMaterial(json::parse(R"({ "type": "textured", "shader": "textured" })"), "m"); },
                     "Missing field 'texture'"),
          "a textured material without \"texture\" gives a clear error");
    clearAllAssets();
}

// ============================================================================ task 79: sorting

static void testSorting(Application& app) {
    std::printf("\n---- task 79: transparent sorting ----\n");
    check(depthAlongView({0, 0, -5}, {0, 0, 0}, {0, 0, -1}) == 5.0f, "distance is measured along the view direction");
    check(std::abs(depthAlongView({3, 0, -5}, {0, 0, 0}, {0, 0, -1}) - 5.0f) < 1e-5f,
          "an object to the side has the same depth as one straight ahead (no straight-line distance)");

    std::vector<RenderCommand> list(3);
    list[0].depth = 2; list[1].depth = 9; list[2].depth = 5;
    sortTransparent(list);
    check(list[0].depth == 9 && list[1].depth == 5 && list[2].depth == 2, "transparent list sorted far -> near");
    sortOpaque(list);
    check(list[0].depth == 2 && list[1].depth == 5 && list[2].depth == 9, "opaque list sorted near -> far");

    // Real scene: the sorting test scene. Groups A and B have the same 3 panes, but B's parent is
    // turned 180 degrees, so in WORLD space B's order is reversed.
    World world;
    ForwardRenderer renderer;
    json scene = loadJsonFile("assets/scenes/test-transparent-sorting.json");
    loadScene(scene, world, renderer, app);
    CameraComponent* camera = renderer.collect(world);
    check(camera != nullptr, "collect() finds the camera");

    const auto& transparent = renderer.getTransparentCommands();
    const auto& opaque = renderer.getOpaqueCommands();
    check(transparent.size() == 6 && opaque.size() == 4, "6 transparent panes (A, B) and 4 opaque (floor + C's panes) are split by material");

    bool farToNear = true;
    for (size_t i = 1; i < transparent.size(); ++i) farToNear = farToNear && transparent[i - 1].depth >= transparent[i].depth;
    check(farToNear, "transparent commands come out far -> near");
    bool nearToFar = true;
    for (size_t i = 1; i < opaque.size(); ++i) nearToFar = nearToFar && opaque[i - 1].depth <= opaque[i].depth;
    check(nearToFar, "opaque commands come out near -> far");

    // In B (parent turned 180 degrees) the red pane is now the FARTHEST of its group.
    Entity* groupB = world.findByName("B parent turned 180 degrees");
    float redB = 0, blueB = 0;
    for (Entity* child : world.getChildren(groupB)) {
        float z = glm::vec3(child->getLocalToWorldMatrix() * glm::vec4(0, 0, 0, 1)).z;
        if (child->name == "red pane") redB = z;
        if (child->name == "blue pane") blueB = z;
    }
    check(redB < blueB, "the parent's rotation reverses B's panes in world space (red is farthest)");
    int redIndex = -1, blueIndex = -1;
    for (size_t i = 0; i < transparent.size(); ++i) {
        glm::vec3 c = transparent[i].center;
        if (std::abs(c.z - redB) < 1e-4f && std::abs(c.x) < 1.0f) redIndex = int(i);
        if (std::abs(c.z - blueB) < 1e-4f && std::abs(c.x) < 1.0f) blueIndex = int(i);
    }
    check(redIndex >= 0 && blueIndex >= 0 && redIndex < blueIndex, "so B's red pane is drawn BEFORE B's blue pane (world-space sorting)");

    renderer.onSceneUnloaded(app);
    world.clear();
    clearAllAssets();
}

// Two full-screen transparent planes that WRITE depth, listed near first (wrong order).
// Correct (far blue first, then near red):  0.5 * red + 0.5 * (0.5 * blue) = (128, 0, 64)
// Wrong   (near red first, blue then fails the depth test):                 (128, 0, 0)
static void testBlendResult(Application& app) {
    std::printf("\n---- task 79: overlapping transparent planes, pixel check ----\n");
    json scene = json::parse(R"({
        "assets": {
            "meshes": { "plane": { "type": "plane" } },
            "materials": {
                "red":  { "type": "tinted", "shader": "tinted", "tint": [1, 0, 0, 0.5], "transparent": true,
                          "pipelineState": { "depthTesting": { "enabled": true }, "blending": { "enabled": true } } },
                "blue": { "type": "tinted", "shader": "tinted", "tint": [0, 0, 1, 0.5], "transparent": true,
                          "pipelineState": { "depthTesting": { "enabled": true }, "blending": { "enabled": true } } }
            }
        },
        "world": [
            { "name": "camera", "components": [ { "type": "Camera", "cameraType": "orthographic", "orthoHeight": 2 } ] },
            { "name": "near red",  "position": [0, 0, -2], "rotation": [90, 0, 0], "scale": [10, 1, 10],
              "components": [ { "type": "Mesh Renderer", "mesh": "plane", "material": "red" } ] },
            { "name": "far blue",  "position": [0, 0, -4], "rotation": [90, 0, 0], "scale": [10, 1, 10],
              "components": [ { "type": "Mesh Renderer", "mesh": "plane", "material": "blue" } ] }
        ],
        "renderer": { "clearColor": [0, 0, 0, 1] }
    })");
    scene["assets"]["shaders"] = SHADERS;

    World world;
    ForwardRenderer renderer;
    loadScene(scene, world, renderer, app);
    Offscreen target({64, 64});
    renderer.render(world, target.size);
    glm::ivec4 c = target.center();
    check(closeColor(c, {128, 0, 64}), "far plane drawn first, near plane blended over it: got " + str(c) + ", want (128, 0, 64)");

    // Task 48: a material that turns off every mask must not stop the next frame's clear.
    // (Without turning the masks back on, glClear would keep the old picture.)
    AssetLoader<Material>::get("red")->pipelineState.colorMask = glm::bvec4(false);
    AssetLoader<Material>::get("red")->pipelineState.depthMask = false;
    AssetLoader<Material>::get("blue")->pipelineState.colorMask = glm::bvec4(false);
    renderer.render(world, target.size);   // frame 1: draws nothing visible, leaves the masks off
    renderer.onSceneLoaded(app, json{{"renderer", {{"clearColor", {0, 1, 0, 1}}}}});   // new clear color: green
    renderer.render(world, target.size);   // frame 2: must clear to green
    c = target.center();
    check(closeColor(c, {0, 255, 0}), "the clear works even after a material turned the color/depth masks off: got " + str(c));

    // Task 47: no camera -> just the clear color, no crash.
    world.markForRemoval(world.findByName("camera"));
    world.deleteMarkedEntities();
    renderer.onSceneLoaded(app, json{{"renderer", {{"clearColor", {0, 0, 1, 1}}}}});
    renderer.render(world, target.size);
    c = target.center();
    check(closeColor(c, {0, 0, 255}), "a scene with no camera is cleared and does not crash: got " + str(c));

    renderer.onSceneUnloaded(app);
    world.clear();
    clearAllAssets();
}

// Task 47: resizing changes the aspect ratio of the projection, so nothing stretches.
static void testFramebufferPresentation(Application& app, GLFWwindow* window) {
    std::printf("\n---- task 54: framebuffer scene pass and presentation ----\n");
    const json scene = json::parse(R"({
        "assets": {
            "meshes": { "plane": { "type": "plane" } },
            "materials": { "solid": { "type": "tinted", "shader": "tinted", "tint": [1, 0, 0, 1] } }
        },
        "world": [
            { "name": "camera", "components": [ { "type": "Camera" } ] },
            { "name": "test plane", "position": [0, 0, -2], "rotation": [90, 0, 0],
              "scale": [10, 1, 10],
              "components": [ { "type": "Mesh Renderer", "mesh": "plane", "material": "solid" } ] }
        ],
        "renderer": { "clearColor": [0.2, 0.4, 0.6, 1.0] }
    })");
    json sceneWithShaders = scene;
    sceneWithShaders["assets"]["shaders"] = SHADERS;

    World world;
    ForwardRenderer renderer;
    loadScene(sceneWithShaders, world, renderer, app);
    int width = 0, height = 0;
    glfwGetFramebufferSize(window, &width, &height);
    check(renderer.renderToWindow(world, window), "scene pass and fullscreen presentation complete");
    GLint drawFramebuffer = -1, readFramebuffer = -1, viewport[4] = {};
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &drawFramebuffer);
    glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &readFramebuffer);
    glGetIntegerv(GL_VIEWPORT, viewport);
    check(drawFramebuffer == 0 && readFramebuffer == 0 && viewport[0] == 0 && viewport[1] == 0 &&
          viewport[2] == width && viewport[3] == height,
          "presentation leaves the default framebuffer and window viewport active");

    glfwGetFramebufferSize(window, &width, &height);
    const Framebuffer* target = renderer.getSceneFramebuffer();
    check(target && target->isComplete() && target->getWidth() == width && target->getHeight() == height,
          "scene color and depth attachments use the window framebuffer dimensions");

    if (target && target->isComplete()) {
        unsigned char pixel[4] = {};
        glBindFramebuffer(GL_READ_FRAMEBUFFER, target->getFramebufferId());
        glReadPixels(width / 2, height / 2, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
        check(closeColor({pixel[0], pixel[1], pixel[2], pixel[3]}, {255, 0, 0}),
              "drawn mesh is present in the off-screen color attachment");

        glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
        glReadBuffer(GL_BACK);
        glFinish();
        glReadPixels(width / 2, height / 2, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
        check(closeColor({pixel[0], pixel[1], pixel[2], pixel[3]}, {255, 0, 0}),
              "fullscreen presentation copies rendered mesh color to the window back buffer");
    }

    const auto readPresentedPixel = [](int x, int y) {
        unsigned char pixel[4] = {};
        glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
        glReadBuffer(GL_BACK);
        glReadPixels(x, y, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
        return glm::ivec4(pixel[0], pixel[1], pixel[2], pixel[3]);
    };
    check(closeColor(readPresentedPixel(0, 0), {255, 0, 0}),
          "scene without post-process configuration is presented unchanged");

    renderer.onSceneLoaded(app, json{{"renderer", {{"postprocess", {{"enabled", false}}}}}});
    check(renderer.renderToWindow(world, window) &&
          closeColor(readPresentedPixel(width / 2, height / 2), {255, 0, 0}) &&
          closeColor(readPresentedPixel(0, 0), {255, 0, 0}),
          "disabled vignette presents both center and edges unchanged");

    const json vignetteConfig = json::parse(R"({
        "renderer": {
            "postprocess": {
                "enabled": true,
                "fs": "shaders/postprocess.frag",
                "uniforms": {
                    "uVignetteStrength": 1.0,
                    "uVignetteRadius": 0.2,
                    "uVignetteSoftness": 0.1
                }
            }
        }
    })");
    renderer.onSceneLoaded(app, vignetteConfig);
    check(renderer.renderToWindow(world, window) &&
          closeColor(readPresentedPixel(width / 2, height / 2), {255, 0, 0}) &&
          closeColor(readPresentedPixel(0, 0), {0, 0, 0}),
          "enabled vignette uses its configured strength, radius and softness uniforms");

    const json zeroStrengthConfig = json::parse(R"({
        "renderer": {
            "postprocess": {
                "enabled": true,
                "uniforms": {
                    "uVignetteStrength": 0.0,
                    "uVignetteRadius": 0.2,
                    "uVignetteSoftness": 0.1
                }
            }
        }
    })");
    renderer.onSceneLoaded(app, zeroStrengthConfig);
    check(renderer.renderToWindow(world, window) &&
          closeColor(readPresentedPixel(0, 0), {255, 0, 0}),
          "zero vignette strength produces an unchanged image");

    bool invalidPostprocessRejected = false;
    try {
        renderer.onSceneLoaded(app, json::parse(R"({
            "renderer": { "postprocess": { "enabled": true,
                "uniforms": { "uVignetteStrength": "dark" } } }
        })"));
    } catch (const EngineError&) {
        invalidPostprocessRejected = true;
    }
    check(invalidPostprocessRejected, "invalid post-process uniform types are rejected safely");

    glfwSetWindowSize(window, 96, 48);
    glfwPollEvents();
    check(renderer.renderToWindow(world, window), "renderer succeeds after a window resize");
    glfwGetFramebufferSize(window, &width, &height);
    target = renderer.getSceneFramebuffer();
    check(target && target->getWidth() == width && target->getHeight() == height && target->isComplete(),
          "off-screen framebuffer follows resized framebuffer pixel dimensions");
    glGetIntegerv(GL_VIEWPORT, viewport);
    check(viewport[2] == width && viewport[3] == height,
          "default framebuffer viewport follows the resized window");

    world.clear();
    Entity* invalidCameraEntity = world.add();
    invalidCameraEntity->localTransform.scale.x = 0.0f;
    invalidCameraEntity->addComponent<CameraComponent>();
    bool renderFailed = false;
    try {
        renderer.renderToWindow(world, window);
    } catch (const EngineError&) {
        renderFailed = true;
    }
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &drawFramebuffer);
    glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &readFramebuffer);
    glGetIntegerv(GL_VIEWPORT, viewport);
    check(renderFailed && drawFramebuffer == 0 && readFramebuffer == 0 &&
          viewport[2] == width && viewport[3] == height,
          "framebuffer binding and viewport are restored when the scene pass throws");

    const GLsizei previousWidth = target ? target->getWidth() : 0;
    const GLsizei previousHeight = target ? target->getHeight() : 0;
    check(!renderer.renderToWindow(world, nullptr), "null window is safely skipped");
    check(target && target->getWidth() == previousWidth && target->getHeight() == previousHeight,
          "skipping an invalid window leaves valid attachments unchanged");

    Framebuffer zeroSizeCheck;
    check(zeroSizeCheck.resize(8, 8) && !zeroSizeCheck.resize(0, 8) &&
          zeroSizeCheck.getWidth() == 8 && zeroSizeCheck.getHeight() == 8,
          "zero-sized resize does not allocate or discard valid attachments");

    renderer.onSceneUnloaded(app);
    world.clear();
    clearAllAssets();
}

static void testBasicMaterialScene(Application& app, GLFWwindow* window) {
    std::printf("\n---- task 72: basic tinted and textured scene ----\n");
    const json scene = loadJsonFile("assets/scenes/test-materials.json");
    World world;
    ForwardRenderer renderer;
    loadScene(scene, world, renderer, app);

    Entity* tintedEntity = world.findByName("tinted teal cube");
    Entity* texturedEntity = world.findByName("textured checker cube");
    auto* tintedRenderer = tintedEntity ? tintedEntity->getComponent<MeshRendererComponent>() : nullptr;
    auto* texturedRenderer = texturedEntity ? texturedEntity->getComponent<MeshRendererComponent>() : nullptr;
    check(tintedRenderer && tintedRenderer->mesh && tintedRenderer->material &&
          dynamic_cast<TintedMaterial*>(tintedRenderer->material) &&
          !dynamic_cast<TexturedMaterial*>(tintedRenderer->material),
          "scene loads the left cube with its TintedMaterial and mesh");
    check(texturedRenderer && texturedRenderer->mesh && texturedRenderer->material &&
          dynamic_cast<TexturedMaterial*>(texturedRenderer->material),
          "scene loads the right cube with its TexturedMaterial and mesh");

    const bool rendered = renderer.renderToWindow(world, window);
    const Framebuffer* target = renderer.getSceneFramebuffer();
    check(rendered && target && target->isComplete(), "basic material scene renders through the existing framebuffer");
    if (!rendered || !target || !target->isComplete()) return;

    const int width = target->getWidth();
    const int height = target->getHeight();
    std::vector<unsigned char> pixels(static_cast<size_t>(width) * height * 4);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, target->getFramebufferId());
    glReadBuffer(GL_COLOR_ATTACHMENT0);
    glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
    int tintedPixelCount = 0;
    int texturedPixelCount = 0;
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            const size_t offset = (static_cast<size_t>(y) * width + x) * 4;
            const int red = pixels[offset + 0];
            const int green = pixels[offset + 1];
            const int blue = pixels[offset + 2];
            if (x < width / 2 && red < 50 && green > 170 && blue > 210) ++tintedPixelCount;
            if (x >= width / 2 && (std::abs(red - 6) > 10 || std::abs(green - 10) > 10 ||
                                   std::abs(blue - 23) > 10)) ++texturedPixelCount;
        }
    }
    check(tintedPixelCount > 20, "tinted teal cube produces visible pixels in the left half of the scene");
    check(texturedPixelCount > 20, "textured checker cube produces visible pixels in the right half of the scene");
}

static void testMaterialSceneVariant(Application& app, GLFWwindow* window) {
    std::printf("\n---- task 76: JSON-only material scene variant ----\n");
    const json baseline = loadJsonFile("assets/scenes/test-materials.json");
    const json variant = loadJsonFile("assets/scenes/test-materials-variant.json");
    check(baseline.at("assets") == variant.at("assets"),
          "variant keeps the baseline mesh, texture, shader, sampler and material asset declarations");

    World world;
    ForwardRenderer renderer;
    loadScene(baseline, world, renderer, app);
    Entity* baselineCamera = world.findByName("test camera");
    Entity* baselineTinted = world.findByName("tinted teal cube");
    Entity* baselineTextured = world.findByName("textured checker cube");
    check(baselineCamera && baselineTinted && baselineTextured,
          "baseline scene loads with its original camera and two objects");
    const glm::vec3 baselineCameraPosition = baselineCamera
        ? baselineCamera->localTransform.position : glm::vec3(0.0f);
    renderer.onSceneUnloaded(app);

    loadScene(variant, world, renderer, app);
    Entity* variantCamera = world.findByName("test camera");
    Entity* variantChecker = world.findByName("checker cube (variant left)");
    Entity* variantTeal = world.findByName("teal cube (variant right)");
    auto* checkerRenderer = variantChecker ? variantChecker->getComponent<MeshRendererComponent>() : nullptr;
    auto* tealRenderer = variantTeal ? variantTeal->getComponent<MeshRendererComponent>() : nullptr;
    check(variantCamera && variantChecker && variantTeal &&
          variantCamera->localTransform.position != baselineCameraPosition,
          "variant loads with its changed camera transform and objects");
    check(checkerRenderer && dynamic_cast<TexturedMaterial*>(checkerRenderer->material) &&
          tealRenderer && dynamic_cast<TintedMaterial*>(tealRenderer->material) &&
          !dynamic_cast<TexturedMaterial*>(tealRenderer->material),
          "variant swaps the existing textured and tinted material assignments");
    check(variantChecker && variantTeal && variantChecker->localTransform.scale.x > variantTeal->localTransform.scale.x &&
          variantChecker->localTransform.position.x < 0.0f && variantTeal->localTransform.position.x > 0.0f,
          "variant places a larger textured cube left and a smaller tinted cube right");
    check(variant.at("renderer").contains("postprocess") &&
          variant.at("renderer").at("postprocess").at("enabled").get<bool>(),
          "variant enables scene-configured post-processing without changing engine code");
    check(renderer.renderToWindow(world, window), "variant scene renders through the existing application renderer");

    renderer.onSceneUnloaded(app);
    world.clear();
    clearAllAssets();
}

static void testHierarchyScene(Application& app, GLFWwindow* window) {
    std::printf("\n---- task 73: hierarchy scene follows parent transforms ----\n");
    const json scene = loadJsonFile("assets/scenes/test-hierarchy.json");
    World world;
    ForwardRenderer renderer;
    loadScene(scene, world, renderer, app);

    Entity* parent = world.findByName("movable group parent");
    Entity* leftChild = world.findByName("left teal child");
    Entity* rightChild = world.findByName("right checker child");
    check(parent && leftChild && rightChild && leftChild->parent == parent && rightChild->parent == parent,
          "scene loader attaches both rendered child entities to the group parent");
    if (!parent || !leftChild || !rightChild) return;
    check(leftChild->getComponent<MeshRendererComponent>() && rightChild->getComponent<MeshRendererComponent>(),
          "both children have mesh renderer components");

    const auto worldPosition = [](const Entity* entity) {
        return glm::vec3(entity->getLocalToWorldMatrix() * glm::vec4(0, 0, 0, 1));
    };
    const glm::vec3 initialLeft = worldPosition(leftChild);
    const glm::vec3 initialRight = worldPosition(rightChild);
    check(glm::length(initialLeft - glm::vec3(-1.45f, 0.85f, 0.0f)) < 1e-4f &&
          glm::length(initialRight - glm::vec3(1.45f, 0.85f, 0.0f)) < 1e-4f,
          "children begin at their distinct local offsets in world space");

    check(renderer.renderToWindow(world, window), "hierarchy scene renders before moving its parent");
    const Framebuffer* target = renderer.getSceneFramebuffer();
    if (!target || !target->isComplete()) {
        check(false, "hierarchy scene framebuffer is complete");
        return;
    }
    const int width = target->getWidth();
    const int height = target->getHeight();
    const auto readPixels = [&]() {
        std::vector<unsigned char> pixels(static_cast<size_t>(width) * height * 4);
        glBindFramebuffer(GL_READ_FRAMEBUFFER, target->getFramebufferId());
        glReadBuffer(GL_COLOR_ATTACHMENT0);
        glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
        return pixels;
    };
    const auto tintedCentroidX = [&](const std::vector<unsigned char>& pixels) {
        long long xSum = 0;
        int count = 0;
        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                const size_t offset = (static_cast<size_t>(y) * width + x) * 4;
                if (pixels[offset] < 50 && pixels[offset + 1] > 170 && pixels[offset + 2] > 210) {
                    xSum += x;
                    ++count;
                }
            }
        }
        return count > 0 ? static_cast<float>(xSum) / count : -1.0f;
    };
    const std::vector<unsigned char> beforeMove = readPixels();
    const float initialTintedX = tintedCentroidX(beforeMove);
    check(initialTintedX >= 0.0f, "the rendered image contains the tinted child before movement");

    parent->localTransform.position = {1.0f, 0.0f, 0.0f};
    const glm::vec3 translatedLeft = worldPosition(leftChild);
    const glm::vec3 translatedRight = worldPosition(rightChild);
    check(glm::length((translatedLeft - initialLeft) - glm::vec3(1, 0, 0)) < 1e-4f &&
          glm::length((translatedRight - initialRight) - glm::vec3(1, 0, 0)) < 1e-4f,
          "parent translation moves both child world positions by the same offset");
    check(renderer.renderToWindow(world, window), "hierarchy scene renders after parent translation");
    const std::vector<unsigned char> translatedPixels = readPixels();
    const float movedTintedX = tintedCentroidX(translatedPixels);
    check(movedTintedX > initialTintedX + 3.0f,
          "parent translation moves the tinted child pixels right in the rendered image");

    const float yaw = glm::radians(30.0f);
    parent->localTransform.rotation.y = yaw;
    const float c = std::cos(yaw), s = std::sin(yaw);
    const glm::vec3 expectedLeft(1.0f + c * -1.45f, 0.85f, -s * -1.45f);
    const glm::vec3 expectedRight(1.0f + c * 1.45f, 0.85f, -s * 1.45f);
    check(glm::length(worldPosition(leftChild) - expectedLeft) < 1e-4f &&
          glm::length(worldPosition(rightChild) - expectedRight) < 1e-4f,
          "parent yaw rotates both child offsets around the group origin");

    renderer.collect(world);
    bool rendererUsesUpdatedMatrices = true;
    for (Entity* child : {leftChild, rightChild}) {
        const auto* childRenderer = child->getComponent<MeshRendererComponent>();
        bool found = false;
        for (const RenderCommand& command : renderer.getOpaqueCommands()) {
            if (command.material != childRenderer->material) continue;
            found = true;
            for (int column = 0; column < 4; ++column) {
                for (int row = 0; row < 4; ++row) {
                    rendererUsesUpdatedMatrices = rendererUsesUpdatedMatrices &&
                        std::abs(command.localToWorld[column][row] - child->getLocalToWorldMatrix()[column][row]) < 1e-5f;
                }
            }
        }
        rendererUsesUpdatedMatrices = rendererUsesUpdatedMatrices && found;
    }
    check(rendererUsesUpdatedMatrices, "renderer commands use each child's updated parent-aware world matrix");
    check(renderer.renderToWindow(world, window), "hierarchy scene renders after parent rotation");
    check(readPixels() != translatedPixels, "parent rotation changes the rendered child image");

    renderer.onSceneUnloaded(app);
    world.clear();
    clearAllAssets();
}

static void testSkyPostprocessScene(Application& app, GLFWwindow* window) {
    std::printf("\n---- task 75: sky and vignette scene ----\n");
    const json scene = loadJsonFile("assets/scenes/test-sky-postprocess.json");
    const auto& rendererConfig = scene.at("renderer");
    check(rendererConfig.contains("sky") && rendererConfig.at("sky").at("texture") == "night_sky" &&
          rendererConfig.at("sky").at("sampler") == "sky",
          "scene enables the existing night sky texture and sampler");
    const auto& postprocess = rendererConfig.at("postprocess");
    const auto& uniforms = postprocess.at("uniforms");
    check(postprocess.at("enabled").get<bool>() && postprocess.at("fs") == "shaders/postprocess.frag" &&
          std::abs(uniforms.at("uVignetteStrength").get<float>() - 0.8f) < 1e-6f &&
          std::abs(uniforms.at("uVignetteRadius").get<float>() - 0.35f) < 1e-6f &&
          std::abs(uniforms.at("uVignetteSoftness").get<float>() - 0.4f) < 1e-6f,
          "scene enables the existing vignette shader with its configured parameters");

    World world;
    ForwardRenderer renderer;
    loadScene(scene, world, renderer, app);
    check(world.findByName("test island ground") && world.findByName("left crystal") &&
          world.findByName("center crystal") && world.findByName("right crystal"),
          "scene loads the ground and all three foreground crystals");

    int width = 0, height = 0;
    glfwGetFramebufferSize(window, &width, &height);
    const auto captureBackBuffer = [&]() {
        std::vector<unsigned char> pixels(static_cast<size_t>(width) * height * 4);
        glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
        glReadBuffer(GL_BACK);
        glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
        return pixels;
    };
    check(renderer.renderToWindow(world, window), "sky scene renders with vignette enabled");
    const std::vector<unsigned char> vignettePixels = captureBackBuffer();

    const Framebuffer* target = renderer.getSceneFramebuffer();
    bool skyPixelsVisible = false;
    if (target && target->isComplete()) {
        std::vector<unsigned char> scenePixels(static_cast<size_t>(width) * height * 4);
        glBindFramebuffer(GL_READ_FRAMEBUFFER, target->getFramebufferId());
        glReadBuffer(GL_COLOR_ATTACHMENT0);
        glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, scenePixels.data());
        int differingTopPixels = 0;
        for (int y = height / 2; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                const size_t offset = (static_cast<size_t>(y) * width + x) * 4;
                if (std::abs(static_cast<int>(scenePixels[offset]) - 6) > 8 ||
                    std::abs(static_cast<int>(scenePixels[offset + 1]) - 10) > 8 ||
                    std::abs(static_cast<int>(scenePixels[offset + 2]) - 23) > 8) {
                    ++differingTopPixels;
                }
            }
        }
        skyPixelsVisible = differingTopPixels > 100;
    }
    check(skyPixelsVisible, "night sky contributes visible pixels behind the foreground scene");

    json withoutVignette = scene;
    withoutVignette["renderer"]["postprocess"]["enabled"] = false;
    renderer.onSceneLoaded(app, withoutVignette);
    check(renderer.renderToWindow(world, window), "same sky scene renders with vignette disabled");
    const std::vector<unsigned char> plainPixels = captureBackBuffer();
    int darkenedChannels = 0;
    bool onlyDarkened = true;
    for (size_t i = 0; i < vignettePixels.size(); i += 4) {
        for (size_t channel = 0; channel < 3; ++channel) {
            const int withEffect = vignettePixels[i + channel];
            const int withoutEffect = plainPixels[i + channel];
            if (withEffect < withoutEffect) ++darkenedChannels;
            if (withEffect > withoutEffect + 1) onlyDarkened = false;
        }
    }
    check(onlyDarkened && darkenedChannels > 100,
          "vignette darkens the final presentation while disabling it restores the unmodified scene");
    const size_t centerOffset = (static_cast<size_t>(height / 2) * width + width / 2) * 4;
    bool centerUnchanged = true;
    for (size_t channel = 0; channel < 3; ++channel) {
        centerUnchanged = centerUnchanged &&
            std::abs(static_cast<int>(vignettePixels[centerOffset + channel]) - plainPixels[centerOffset + channel]) <= 1;
    }
    check(centerUnchanged, "vignette leaves the image center unchanged");

    renderer.onSceneUnloaded(app);
    world.clear();
    clearAllAssets();
}

static void testResizeAndAspectSynchronization(Application& app, GLFWwindow* window) {
    std::printf("\n---- task 80: resize and camera aspect synchronization ----\n");
    const json scene = json::parse(R"({
        "assets": {},
        "world": [
            { "name": "resize test camera", "components": [ { "type": "Camera", "cameraType": "perspective", "fovY": 60 } ] }
        ],
        "renderer": { "clearColor": [0.2, 0.4, 0.6, 1.0] }
    })");
    World world;
    ForwardRenderer renderer;
    loadScene(scene, world, renderer, app);
    Entity* cameraEntity = world.findByName("resize test camera");
    CameraComponent* camera = cameraEntity ? cameraEntity->getComponent<CameraComponent>() : nullptr;
    check(camera != nullptr, "resize scene loads its perspective camera");
    if (!camera) return;

    const std::vector<glm::ivec2> requestedSizes = {
        {1280, 720}, {1600, 900}, {720, 1055}, {800, 800}
    };
    GLuint framebufferId = 0;
    GLuint colorTextureId = 0;
    for (const glm::ivec2 requested : requestedSizes) {
        glfwSetWindowSize(window, requested.x, requested.y);
        glfwPollEvents();

        int pixelWidth = 0, pixelHeight = 0;
        glfwGetFramebufferSize(window, &pixelWidth, &pixelHeight);
        const std::string label = std::to_string(requested.x) + "x" + std::to_string(requested.y) +
                                  " request (" + std::to_string(pixelWidth) + "x" +
                                  std::to_string(pixelHeight) + " framebuffer pixels)";
        check(pixelWidth > 0 && pixelHeight > 0, label + " has valid framebuffer pixels");
        if (pixelWidth <= 0 || pixelHeight <= 0) continue;

        check(renderer.renderToWindow(world, window), label + " renders successfully");
        const Framebuffer* target = renderer.getSceneFramebuffer();
        check(target && target->isComplete() && target->getWidth() == pixelWidth &&
              target->getHeight() == pixelHeight,
              label + " framebuffer dimensions and completeness match GLFW pixels");
        if (!target || !target->isComplete()) continue;

        if (framebufferId == 0) framebufferId = target->getFramebufferId();
        if (colorTextureId == 0) colorTextureId = target->getColorTextureId();
        check(target->getFramebufferId() == framebufferId && target->getColorTextureId() == colorTextureId,
              label + " reuses the framebuffer and color texture while reallocating their storage");

        GLint textureWidth = 0, textureHeight = 0;
        glBindTexture(GL_TEXTURE_2D, target->getColorTextureId());
        glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &textureWidth);
        glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_HEIGHT, &textureHeight);
        check(textureWidth == pixelWidth && textureHeight == pixelHeight,
              label + " color attachment storage matches the pixel dimensions");

        GLint depthObjectType = 0, depthObjectName = 0;
        glBindFramebuffer(GL_FRAMEBUFFER, target->getFramebufferId());
        glGetFramebufferAttachmentParameteriv(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT,
            GL_FRAMEBUFFER_ATTACHMENT_OBJECT_TYPE, &depthObjectType);
        glGetFramebufferAttachmentParameteriv(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT,
            GL_FRAMEBUFFER_ATTACHMENT_OBJECT_NAME, &depthObjectName);
        GLint depthWidth = 0, depthHeight = 0;
        if (depthObjectType == GL_RENDERBUFFER) {
            glBindRenderbuffer(GL_RENDERBUFFER, static_cast<GLuint>(depthObjectName));
            glGetRenderbufferParameteriv(GL_RENDERBUFFER, GL_RENDERBUFFER_WIDTH, &depthWidth);
            glGetRenderbufferParameteriv(GL_RENDERBUFFER, GL_RENDERBUFFER_HEIGHT, &depthHeight);
        }
        check(depthObjectType == GL_RENDERBUFFER && depthWidth == pixelWidth && depthHeight == pixelHeight,
              label + " depth renderbuffer storage matches the pixel dimensions");

        GLint viewport[4] = {};
        glGetIntegerv(GL_VIEWPORT, viewport);
        check(viewport[0] == 0 && viewport[1] == 0 && viewport[2] == pixelWidth && viewport[3] == pixelHeight,
              label + " presentation viewport matches the framebuffer pixels");

        const float aspect = static_cast<float>(pixelWidth) / static_cast<float>(pixelHeight);
        const glm::mat4 projection = camera->getProjectionMatrix({pixelWidth, pixelHeight});
        const float expectedXScale = 1.0f / (std::tan(glm::radians(camera->fovY) * 0.5f) * aspect);
        const float expectedYScale = 1.0f / std::tan(glm::radians(camera->fovY) * 0.5f);
        check(std::abs(projection[0][0] - expectedXScale) < 1e-4f &&
              std::abs(projection[1][1] - expectedYScale) < 1e-4f,
              label + " perspective projection uses the actual framebuffer aspect ratio");

        unsigned char pixel[4] = {};
        glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
        glReadBuffer(GL_BACK);
        glReadPixels(pixelWidth / 2, pixelHeight / 2, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
        check(closeColor({pixel[0], pixel[1], pixel[2], pixel[3]}, {51, 102, 153}),
              label + " presents a rendered frame after resizing");
    }

    const Framebuffer* target = renderer.getSceneFramebuffer();
    const GLsizei preservedWidth = target ? target->getWidth() : 0;
    const GLsizei preservedHeight = target ? target->getHeight() : 0;
    const GLuint preservedFramebuffer = target ? target->getFramebufferId() : 0;
    const GLuint preservedColor = target ? target->getColorTextureId() : 0;

    glfwIconifyWindow(window);
    glfwPollEvents();
    int minimizedWidth = 0, minimizedHeight = 0;
    glfwGetFramebufferSize(window, &minimizedWidth, &minimizedHeight);
    if (minimizedWidth <= 0 || minimizedHeight <= 0) {
        check(!renderer.renderToWindow(world, window), "zero-sized minimized framebuffer skips rendering");
        check(target && target->isComplete() && target->getWidth() == preservedWidth &&
              target->getHeight() == preservedHeight && target->getFramebufferId() == preservedFramebuffer &&
              target->getColorTextureId() == preservedColor,
              "minimizing preserves the last valid framebuffer and attachments");
    } else {
        std::printf("[SKIP] Hidden GLFW window did not expose zero framebuffer dimensions after iconification (%dx%d).\n",
                    minimizedWidth, minimizedHeight);
    }

    glfwRestoreWindow(window);
    glfwSetWindowSize(window, 800, 800);
    glfwPollEvents();
    int restoredWidth = 0, restoredHeight = 0;
    glfwGetFramebufferSize(window, &restoredWidth, &restoredHeight);
    check(restoredWidth > 0 && restoredHeight > 0 && renderer.renderToWindow(world, window),
          "restoring to a square window resumes rendering");
    target = renderer.getSceneFramebuffer();
    check(target && target->isComplete() && target->getWidth() == restoredWidth &&
          target->getHeight() == restoredHeight,
          "restored framebuffer attachments match the current GLFW pixel dimensions");

    Framebuffer zeroSizeGuard;
    check(zeroSizeGuard.resize(32, 24), "zero-size guard creates a valid initial framebuffer");
    const GLuint zeroGuardId = zeroSizeGuard.getFramebufferId();
    const GLuint zeroGuardColor = zeroSizeGuard.getColorTextureId();
    check(!zeroSizeGuard.resize(0, 0) && zeroSizeGuard.isComplete() &&
          zeroSizeGuard.getWidth() == 32 && zeroSizeGuard.getHeight() == 24 &&
          zeroSizeGuard.getFramebufferId() == zeroGuardId && zeroSizeGuard.getColorTextureId() == zeroGuardColor,
          "zero-sized allocation request preserves existing framebuffer resources");

    renderer.onSceneUnloaded(app);
    world.clear();
    clearAllAssets();
}

static bool matrixNear(const glm::mat4& actual, const glm::mat4& expected, float tolerance = 1e-5f) {
    for (int column = 0; column < 4; ++column) {
        for (int row = 0; row < 4; ++row) {
            if (std::abs(actual[column][row] - expected[column][row]) > tolerance) return false;
        }
    }
    return true;
}

static float projectedDepth(const glm::mat4& projection, float viewDistance) {
    const glm::vec4 clip = projection * glm::vec4(0.0f, 0.0f, -viewDistance, 1.0f);
    return clip.z / clip.w;
}

static void testCameraProjectionAndJson() {
    std::printf("\n---- task 81: perspective and orthographic cameras ----\n");

    World perspectiveWorld;
    perspectiveWorld.deserialize(json::parse(R"([
        { "name": "perspective camera", "position": [3, 2, 5], "rotation": [8, 23, 0],
          "components": [ { "type": "Camera", "cameraType": "perspective", "fovY": 70, "near": 0.25, "far": 250 } ] }
    ])"));
    Entity* perspectiveEntity = perspectiveWorld.findByName("perspective camera");
    CameraComponent* perspective = perspectiveEntity ? perspectiveEntity->getComponent<CameraComponent>() : nullptr;
    check(perspective && perspective->getCameraType() == CameraType::Perspective &&
          perspective->getFieldOfViewDegrees() == 70.0f && perspective->getNearPlane() == 0.25f &&
          perspective->getFarPlane() == 250.0f,
          "perspective JSON camera type, degree FOV, near and far values deserialize");
    if (!perspective) return;

    const float wideAspect = 16.0f / 9.0f;
    const glm::mat4 perspectiveWide = perspective->getProjectionMatrix(wideAspect);
    const glm::mat4 expectedPerspective = glm::perspective(glm::radians(70.0f), wideAspect, 0.25f, 250.0f);
    check(matrixNear(perspectiveWide, expectedPerspective),
          "perspective matrix matches GLM using FOV converted from degrees");
    check(std::abs(perspectiveWide[1][1] - 1.0f / std::tan(glm::radians(35.0f))) < 1e-5f,
          "perspective vertical scale uses the configured 70-degree vertical FOV");

    const glm::mat4 perspectiveSquare = perspective->getProjectionMatrix(1.0f);
    check(std::abs(perspectiveWide[0][0] - perspectiveSquare[0][0] / wideAspect) < 1e-5f &&
          std::abs(perspectiveWide[1][1] - perspectiveSquare[1][1]) < 1e-6f,
          "perspective aspect changes horizontal scale while preserving vertical FOV");
    check(std::abs(projectedDepth(perspectiveWide, perspective->getNearPlane()) + 1.0f) < 1e-4f &&
          std::abs(projectedDepth(perspectiveWide, perspective->getFarPlane()) - 1.0f) < 1e-4f,
          "perspective near and far planes map to OpenGL NDC depth -1 and +1");

    const glm::mat4 perspectiveView = perspective->getViewMatrix();
    const glm::mat4 perspectiveVP = perspective->getViewProjectionMatrix(wideAspect);
    check(matrixNear(perspectiveVP, perspectiveWide * perspectiveView) &&
          matrixNear(perspective->getViewProjectionMatrix({1600, 900}),
                     perspective->getProjectionMatrix({1600, 900}) * perspectiveView),
          "perspective view-projection is projection multiplied by the parent-aware view matrix");

    World orthographicWorld;
    orthographicWorld.deserialize(json::parse(R"([
        { "name": "orthographic camera", "position": [-2, 4, 6], "rotation": [0, -15, 0],
          "components": [ { "type": "Camera", "cameraType": "orthographic", "orthoHeight": 8, "fovY": 60, "near": 0.5, "far": 50 } ] }
    ])"));
    Entity* orthographicEntity = orthographicWorld.findByName("orthographic camera");
    CameraComponent* orthographic = orthographicEntity ? orthographicEntity->getComponent<CameraComponent>() : nullptr;
    check(orthographic && orthographic->getCameraType() == CameraType::Orthographic &&
          orthographic->getOrthographicHeight() == 8.0f && orthographic->getNearPlane() == 0.5f &&
          orthographic->getFarPlane() == 50.0f,
          "orthographic JSON camera type, height, near and far values deserialize");
    if (!orthographic) return;

    const float orthoAspect = 2.0f;
    const glm::mat4 orthoWide = orthographic->getProjectionMatrix(orthoAspect);
    const glm::mat4 expectedOrtho = glm::ortho(-8.0f, 8.0f, -4.0f, 4.0f, 0.5f, 50.0f);
    check(matrixNear(orthoWide, expectedOrtho),
          "orthographic projection uses height 8 and derives width 16 from aspect 2");
    const glm::mat4 orthoSquare = orthographic->getProjectionMatrix(1.0f);
    check(std::abs(orthoWide[0][0] - 0.125f) < 1e-6f && std::abs(orthoWide[1][1] - 0.25f) < 1e-6f &&
          std::abs(orthoSquare[0][0] - orthoWide[0][0] * 2.0f) < 1e-6f &&
          std::abs(orthoSquare[1][1] - orthoWide[1][1]) < 1e-6f,
          "orthographic width expands with aspect ratio while height stays fixed");
    orthographic->fovY = 110.0f;
    check(matrixNear(orthographic->getProjectionMatrix(orthoAspect), orthoWide),
          "orthographic projection does not use the perspective FOV");
    check(std::abs(projectedDepth(orthoWide, orthographic->getNearPlane()) + 1.0f) < 1e-4f &&
          std::abs(projectedDepth(orthoWide, orthographic->getFarPlane()) - 1.0f) < 1e-4f,
          "orthographic near and far planes map to OpenGL NDC depth -1 and +1");
    const glm::mat4 orthoView = orthographic->getViewMatrix();
    check(matrixNear(orthographic->getViewProjectionMatrix(orthoAspect), orthoWide * orthoView),
          "orthographic view-projection uses projection multiplied by view");

    CameraComponent defaults;
    defaults.deserialize(json::object());
    check(defaults.getCameraType() == CameraType::Perspective && defaults.getFieldOfViewDegrees() == 60.0f &&
          defaults.getOrthographicHeight() == 10.0f && defaults.getNearPlane() == 0.1f &&
          defaults.getFarPlane() == 100.0f,
          "omitted optional camera fields retain the documented defaults");

    check(matrixNear(perspective->getProjectionMatrix(0.0f), perspective->getProjectionMatrix(1.0f)) &&
          matrixNear(perspective->getProjectionMatrix(-2.0f), perspective->getProjectionMatrix(1.0f)) &&
          matrixNear(perspective->getProjectionMatrix(std::numeric_limits<float>::quiet_NaN()),
                     perspective->getProjectionMatrix(1.0f)),
          "zero, negative and non-finite aspect ratios use the existing safe square fallback");

    check(throwsWith([] { CameraComponent c; c.deserialize(json{{"fovY", 0.0f}}); }, "fovY") &&
          throwsWith([] { CameraComponent c; c.deserialize(json{{"fovY", 180.0f}}); }, "fovY") &&
          throwsWith([] { CameraComponent c; c.deserialize(json{{"fovY", -1.0f}}); }, "fovY"),
          "zero, negative and 180-degree FOV values are rejected");
    check(throwsWith([] { CameraComponent c; c.deserialize(json{{"orthoHeight", 0.0f}}); }, "orthoHeight") &&
          throwsWith([] { CameraComponent c; c.deserialize(json{{"orthoHeight", -2.0f}}); }, "orthoHeight"),
          "zero and negative orthographic heights are rejected");
    check(throwsWith([] { CameraComponent c; c.deserialize(json{{"near", 0.0f}}); }, "near") &&
          throwsWith([] { CameraComponent c; c.deserialize(json{{"near", -0.1f}}); }, "near") &&
          throwsWith([] { CameraComponent c; c.deserialize(json{{"near", 2.0f}, {"far", 2.0f}}); }, "far") &&
          throwsWith([] { CameraComponent c; c.deserialize(json{{"near", 3.0f}, {"far", 2.0f}}); }, "far"),
          "nonpositive near planes and far planes not greater than near are rejected");
    check(throwsWith([] {
              CameraComponent c;
              c.deserialize(json{{"fovY", std::numeric_limits<float>::infinity()}});
          }, "fovY") &&
          throwsWith([] {
              CameraComponent c;
              c.deserialize(json{{"orthoHeight", std::numeric_limits<float>::quiet_NaN()}});
          }, "orthoHeight"),
          "non-finite camera projection values are rejected");
}

static void testAspect() {
    std::printf("\n---- task 47: aspect ratio follows the window size ----\n");
    World world;
    Entity* e = world.add();
    auto* camera = e->addComponent<CameraComponent>();
    glm::mat4 wide = camera->getProjectionMatrix({1600, 800});
    glm::mat4 square = camera->getProjectionMatrix({800, 800});
    check(std::abs(square[0][0] / wide[0][0] - 2.0f) < 1e-4f && std::abs(square[1][1] - wide[1][1]) < 1e-6f,
          "a window twice as wide shows twice as much horizontally, the same vertically");
    camera->cameraType = CameraType::Orthographic;
    wide = camera->getProjectionMatrix({1600, 800});
    square = camera->getProjectionMatrix({800, 800});
    check(std::abs(square[0][0] / wide[0][0] - 2.0f) < 1e-4f, "same for the orthographic camera");
    check(camera->getProjectionMatrix({0, 0}) == camera->getProjectionMatrix({1, 1}), "a minimized (0 x 0) window does not divide by zero");
}

// ============================================================================

// ============================================================================ Phase 3: lighting

// A white floor seen from above by an orthographic camera, with any lights and material fields.
static json litScene(const json& lights, const json& materialFields = json::object(), const json& ambient = {0, 0, 0}) {
    json scene = json::parse(R"({
        "assets": {
            "shaders": { "lit": { "vs": "assets/shaders/lit.vert", "fs": "assets/shaders/lit.frag" } },
            "textures": { "checker": "assets/textures/checker.png" },
            "samplers": { "mip": { "MIN_FILTER": "GL_LINEAR_MIPMAP_LINEAR", "MAG_FILTER": "GL_LINEAR" } },
            "meshes": { "plane": { "type": "plane" } },
            "materials": { "floor": { "type": "lit", "shader": "lit", "sampler": "mip",
                                      "pipelineState": { "depthTesting": { "enabled": true } } } }
        },
        "world": [
            { "name": "camera", "position": [0, 5, 0], "rotation": [-90, 0, 0],
              "components": [ { "type": "Camera", "cameraType": "orthographic", "orthoHeight": 8, "near": 0.1, "far": 20 } ] },
            { "name": "floor", "scale": [8, 1, 8], "components": [ { "type": "Mesh Renderer", "mesh": "plane", "material": "floor" } ] }
        ] })");
    scene["assets"]["materials"]["floor"].update(materialFields);
    scene["renderer"]["ambientLight"] = ambient;
    for (const auto& light : lights) scene["world"].push_back(light);
    return scene;
}

static json lightEntity(const char* name, json position, json rotation, json component) {
    component["type"] = "Light";
    return {{"name", name}, {"position", position}, {"rotation", rotation}, {"components", json::array({component})}};
}

static void testLighting(Application& app) {
    while (glGetError() != GL_NO_ERROR) {}   // errors left by earlier tests are not ours
    std::printf("\n---- Phase 3 (R1-R4): lit material and lights ----\n");
    const int texturesBefore = GPUCounter::textures;
    World world;
    ForwardRenderer renderer;
    Offscreen target({80, 80});
    // World (x, z) on the floor -> pixel. The view is 8 units = 80 pixels; up on the screen is -z.
    auto at = [&](float x, float z) { return target.pixel(int(40 + x * 10), int(40 - z * 10)); };
    auto draw = [&](const json& scene) {
        loadScene(scene, world, renderer, app);
        glBindFramebuffer(GL_FRAMEBUFFER, target.fbo);
        renderer.render(world, target.size);
    };
    const json down = {-90, 0, 0};
    const json red = lightEntity("red moon", {0, 0, 0}, down, {{"lightType", "directional"}, {"color", {0.4, 0, 0}}});
    const json green = lightEntity("green lamp", {-2, 1, 0}, {0, 0, 0}, {{"lightType", "point"}, {"color", {0, 0.8, 0}}, {"attenuation", {1, 0, 1}}});
    const json blue = lightEntity("blue spot", {2, 2, 0}, down, {{"lightType", "spot"}, {"color", {0, 0, 0.8}}, {"attenuation", {1, 0, 0}}, {"coneAngles", {15, 25}}});

    draw(litScene(json::array(), json::object(), {0.2, 0.4, 0.6}));
    check(closeColor(target.center(), {51, 102, 153}), "no lights: only \"ambientLight\" " + str(target.center()));
    check(renderer.getLights().empty(), "and the renderer found 0 lights");

    draw(litScene(json::array({red})));
    check(closeColor(target.center(), {102, 0, 0}) && closeColor(at(3, 3), {102, 0, 0}), "directional light: the same everywhere " + str(target.center()));

    draw(litScene(json::array({green})));
    glm::ivec4 under = at(-2, 0), far_ = at(2, 0);
    check(closeColor(under, {0, 102, 0}, 4), "point light: 0.8 / (1 + 1 * 1^2) right under it " + str(under));
    check(far_.g < 15 && under.g > 80, "and it fades with distance " + str(far_));

    draw(litScene(json::array({blue})));
    check(closeColor(at(2, 0), {0, 0, 204}, 4), "spot light: full inside the inner cone " + str(at(2, 0)));
    check(closeColor(at(2, 1.5f), {0, 0, 0}) && closeColor(at(-2, 0), {0, 0, 0}), "and nothing outside the outer cone");

    draw(litScene(json::array({red, green, blue})));
    check(renderer.getLights().size() == 3, "three lights of different types are collected");
    glm::ivec4 left = at(-2, 0), right = at(2, 0);
    check(std::abs(left.r - 102) < 4 && left.g > 80 && right.b > 180 && std::abs(right.r - 102) < 4,
          "all of them light the SAME object: left " + str(left) + ", right " + str(right));

    // A light is a child: it moves with its parent and disappears with it.
    world.markForRemoval(world.findByName("blue spot"));
    glBindFramebuffer(GL_FRAMEBUFFER, target.fbo);
    renderer.render(world, target.size);
    check(renderer.getLights().size() == 2 && at(2, 0).b < 10, "a light that is marked for removal goes out in the same frame");

    // Turning the floor over: its normal points away from the light.
    json flipped = litScene(json::array({red}));
    flipped["world"][1]["rotation"] = {180, 0, 0};
    draw(flipped);
    check(closeColor(target.center(), {0, 0, 0}), "a surface that faces away from the light stays dark (normal matrix)");

    // R3: the maps.
    draw(litScene(json::array(), {{"emission", "checker"}}));
    check(target.center().r + at(1, 1).r + at(0.3f, 1).r > 0, "the emission map glows without any light");
    draw(litScene(json::array(), {{"ambientOcclusion", "checker"}}, {1, 1, 1}));
    int darkest = 255, brightest = 0;
    for (int x = 4; x < 80; x += 4) { int r = target.pixel(x, 22).r; darkest = std::min(darkest, r); brightest = std::max(brightest, r); }
    check(brightest - darkest > 30, "the ambient occlusion map darkens ambient light");
    const auto* lit = dynamic_cast<LitMaterial*>(AssetLoader<Material>::get("floor"));
    check(lit && lit->isLit() && lit->maps[LitMaterial::ALBEDO] == lit->maps[LitMaterial::ROUGHNESS] &&
          lit->maps[LitMaterial::SPECULAR] == lit->maps[LitMaterial::EMISSION] && lit->maps[LitMaterial::ALBEDO] != lit->maps[LitMaterial::EMISSION],
          "missing maps share one white and one black 1x1 texture");

    // More than 16 lights must not break the shader.
    json many = json::array();
    for (int i = 0; i < 20; ++i) many.push_back(lightEntity("extra", {0, 0, 0}, down, {{"lightType", "directional"}, {"color", {0.01, 0, 0}}}));
    draw(litScene(many));
    check(int(renderer.getLights().size()) == ForwardRenderer::MAX_LIGHTS, "20 lights: only the first 16 are used, with a warning");
    check(throwsWith([&] { loadScene(litScene(json::array(), json::object(), {1, 2}), world, renderer, app); }, "ambientLight"), "a wrong \"ambientLight\" gives a clear error");

    // H4
    json vignette = litScene(json::array({red}));
    vignette["renderer"]["postprocess"] = {{"uniforms", {{"uVignetteStrength", 0.3}}}};
    loadScene(vignette, world, renderer, app);
    check(std::abs(renderer.getVignetteStrength() - 0.3f) < 1e-5f, "the vignette strength is read from the scene");
    renderer.setVignetteStrength(5.0f);
    check(renderer.getVignetteStrength() == 1.0f, "the game can change it, and it stays between 0 and 1");
    loadScene(vignette, world, renderer, app);
    check(std::abs(renderer.getVignetteStrength() - 0.3f) < 1e-5f, "loading a scene puts it back");

    world.clear();
    renderer.onSceneUnloaded(app);
    clearAllAssets();
    check(GPUCounter::textures <= texturesBefore, "unloading frees the default textures too");
    check(glGetError() == GL_NO_ERROR, "no OpenGL errors");
}

// Every Phase 3 scene loads and draws, and a simple "bot" can finish the real level in time.
static void testPhase3Scenes(Application& app) {
    std::printf("\n---- Phase 3 (M4): the scene files ----\n");
    World world;
    ForwardRenderer renderer;
    GameSystem game;
    Offscreen target({160, 90});
    for (const char* name : {"nour-lighting", "test-lighting", "win", "lose", "crystal-collector"}) {
        const json scene = loadJsonFile(std::string("assets/scenes/") + name + ".json");
        loadScene(scene, world, renderer, app);
        game.start(world, scene);
        glBindFramebuffer(GL_FRAMEBUFFER, target.fbo);
        renderer.render(world, target.size);
        check(glGetError() == GL_NO_ERROR && !renderer.getLights().empty() && int(renderer.getLights().size()) <= ForwardRenderer::MAX_LIGHTS,
              std::string(name) + ".json: draws, " + std::to_string(renderer.getLights().size()) + " lights");
        const json rules = scene.value("game", json::object());
        for (const char* field : {"winScene", "loseScene", "nextScene"})
            if (rules.contains(field)) check(std::filesystem::exists(rules[field].get<std::string>()), std::string("  its ") + field + " exists");
    }

    // Walk to the nearest crystal, around obstacles, with the real collision and game code.
    Entity* player = findPlayer(world);
    const float speed = player->getComponent<FreeCameraControllerComponent>()->speed, dt = 1.0f / 60.0f;
    const float startHeight = player->localTransform.position.y;
    float side = 0.0f;   // seconds left of a side step after getting stuck
    bool insideWalls = true;
    while (game.getStatus() == GameStatus::Playing) {
        glm::vec3& p = player->localTransform.position;
        glm::vec3 best(0.0f);
        float bestDistance = 1e9f;
        for (const auto& e : world.getEntities()) {
            if (!e->getComponent<CollectibleComponent>()) continue;
            glm::vec3 d = e->localTransform.position - p;
            d.y = 0;
            if (glm::length(d) < bestDistance) { bestDistance = glm::length(d); best = d; }
        }
        glm::vec3 direction = glm::normalize(best);
        if (side > 0.0f) { direction = glm::vec3(-direction.z, 0, direction.x); side -= dt; }
        const glm::vec3 before = p;
        p += direction * speed * dt;
        CollisionSystem::resolve(world);
        if (glm::length(p - before) < 0.3f * speed * dt) side = 0.3f;
        if (std::abs(p.x) > 24.0f || std::abs(p.z) > 24.0f) insideWalls = false;
        game.step(world, dt);
        world.deleteMarkedEntities();
    }
    check(game.getStatus() == GameStatus::Won, "a bot that only WALKS wins the real level: " + std::to_string(game.getCollected()) + " of " +
          std::to_string(game.getTotal()) + " crystals, " + std::to_string(int(game.getTimeLeft())) + " s left");
    check(insideWalls && player->localTransform.position.y == startHeight, "and it never left the island or changed height");

    // Walk into the edge of the island.
    for (int i = 0; i < 1200; ++i) {
        player->localTransform.position += glm::vec3(1, 0, 0.2f) * speed * dt;
        CollisionSystem::resolve(world);
    }
    check(std::abs(player->localTransform.position.x) < 24.0f, "the invisible walls keep the player on the island");
    renderer.render(world, target.size);
    check(renderer.getLights().size() == 3, "after collecting everything only the moon and the two lantern lights are left");

    world.clear();
    renderer.onSceneUnloaded(app);
}

int main(int argc, char** argv) {
    (void)argc; (void)argv;
    goToExecutableFolder();   // assets/ is next to the exe

    if (!glfwInit()) { std::printf("[FAIL] could not start GLFW\n"); return 1; }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);   // hidden: we only need the OpenGL context
    GLFWwindow* window = glfwCreateWindow(64, 64, "renderer test", nullptr, nullptr);
    if (!window) { std::printf("[FAIL] could not create an OpenGL 3.3 context\n"); glfwTerminate(); return 1; }
    glfwMakeContextCurrent(window);
    gladLoadGL(glfwGetProcAddress);

    registerAllComponents();
    Application app{AppConfig{}};   // never run(): the renderer only needs it as a parameter

    try {
        testPipelineStateJson();
        testPipelineStateSetup();
        testMeshTangentData();
        testMaterials();
        testSorting(app);
        testBlendResult(app);
        testFramebufferPresentation(app, window);
        testBasicMaterialScene(app, window);
        testMaterialSceneVariant(app, window);
        testHierarchyScene(app, window);
        testSkyPostprocessScene(app, window);
        testResizeAndAspectSynchronization(app, window);
        testCameraProjectionAndJson();
        testAspect();
        testLighting(app);
        testPhase3Scenes(app);
    } catch (const std::exception& e) {
        std::printf("[FAIL] unexpected error: %s\n", e.what());
        ++failures;
    }

    clearAllAssets();   // before the context is destroyed
    glfwDestroyWindow(window);
    glfwTerminate();

    std::printf("\n%s (%d failed)\n", failures == 0 ? "ALL RENDERER TESTS PASSED" : "SOME RENDERER TESTS FAILED", failures);
    return failures == 0 ? 0 : 1;
}
