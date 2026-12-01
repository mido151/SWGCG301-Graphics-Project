#include "mesh-utils.hpp"

#include <cmath>
#include <filesystem>
#include <map>
#include <tuple>

#include <glm/gtc/constants.hpp>

#include "../common/errors.hpp"

// tinyobjloader's function bodies are compiled once in Hesham's
// vendor/tinyobjloader/tiny_obj_loader.cpp, so here we only include the declarations.
#include <tiny_obj_loader.h>

namespace our::mesh_utils {

    Mesh* loadOBJ(const std::string& filePath) {
        if (!std::filesystem::exists(filePath)) {
            fail("Missing model file: '" + filePath + "'. Working directory is: " +
                 std::filesystem::current_path().string());
        }

        tinyobj::attrib_t attrib;
        std::vector<tinyobj::shape_t> shapes;
        std::vector<tinyobj::material_t> materials;   // .mtl files are ignored: our materials come from the scene file
        std::string warning, error;
        if (!tinyobj::LoadObj(&attrib, &shapes, &materials, &warning, &error, filePath.c_str())) {
            fail("Could not read OBJ '" + filePath + "': " + error);
        }
        if (!warning.empty() && warning.find("material") == std::string::npos) {
            warn("OBJ '" + filePath + "': " + warning);
        }

        std::vector<Vertex> vertices;
        std::vector<GLuint> elements;

        // In an OBJ file, a face corner is "position index / uv index / normal index".
        // The same corner is shared by several triangles, so we keep a map from that index
        // triple to the vertex we already created. This avoids duplicate vertices.
        std::map<std::tuple<int, int, int>, GLuint> seen;

        for (const auto& shape : shapes) {
            for (const auto& index : shape.mesh.indices) {   // tinyobj already split faces into triangles
                auto key = std::make_tuple(index.vertex_index, index.texcoord_index, index.normal_index);
                auto it = seen.find(key);
                if (it != seen.end()) { elements.push_back(it->second); continue; }

                Vertex v{};
                v.position = {attrib.vertices[3 * index.vertex_index + 0],
                              attrib.vertices[3 * index.vertex_index + 1],
                              attrib.vertices[3 * index.vertex_index + 2]};
                if (!attrib.colors.empty()) {   // tinyobj fills colors with 1.0 when the file has none
                    v.color = glm::u8vec4(glm::clamp(glm::vec3(attrib.colors[3 * index.vertex_index + 0],
                                                               attrib.colors[3 * index.vertex_index + 1],
                                                               attrib.colors[3 * index.vertex_index + 2]), 0.0f, 1.0f) * 255.0f, 255);
                }
                if (index.texcoord_index >= 0) {
                    v.texCoord = {attrib.texcoords[2 * index.texcoord_index + 0],
                                  attrib.texcoords[2 * index.texcoord_index + 1]};
                }
                if (index.normal_index >= 0) {
                    v.normal = {attrib.normals[3 * index.normal_index + 0],
                                attrib.normals[3 * index.normal_index + 1],
                                attrib.normals[3 * index.normal_index + 2]};
                }

                GLuint newIndex = static_cast<GLuint>(vertices.size());
                vertices.push_back(v);
                seen[key] = newIndex;
                elements.push_back(newIndex);
            }
        }

        if (elements.empty()) fail("OBJ '" + filePath + "' has no triangles.");
        return new Mesh(vertices, elements);
    }

    Mesh* sphere(int segments, int rings) {
        std::vector<Vertex> vertices;
        std::vector<GLuint> elements;

        // One vertex per (ring, segment) grid point. We repeat the first column at the end
        // (segment == segments) so the texture seam has u = 1 instead of jumping back to 0.
        for (int r = 0; r <= rings; ++r) {
            float v = float(r) / rings;                          // 0 at the bottom, 1 at the top
            float phi = glm::pi<float>() * (v - 0.5f);           // -90deg .. +90deg (latitude)
            for (int s = 0; s <= segments; ++s) {
                float u = float(s) / segments;
                float theta = glm::two_pi<float>() * u;          // 0 .. 360deg (longitude)
                glm::vec3 p = {std::cos(phi) * std::cos(theta), std::sin(phi), -std::cos(phi) * std::sin(theta)};
                vertices.push_back({p, {255, 255, 255, 255}, {u, v}, p});   // on a unit sphere the normal is the position
            }
        }
        // Two triangles per grid cell, counter-clockwise when seen from outside.
        for (int r = 0; r < rings; ++r) {
            for (int s = 0; s < segments; ++s) {
                GLuint a = r * (segments + 1) + s;   // bottom-left
                GLuint b = a + 1;                    // bottom-right
                GLuint c = a + (segments + 1);       // top-left
                GLuint d = c + 1;                    // top-right
                elements.insert(elements.end(), {a, b, d, a, d, c});
            }
        }
        return new Mesh(vertices, elements);
    }

    Mesh* plane(float uvScale) {
        const glm::vec3 up = {0, 1, 0};
        std::vector<Vertex> vertices = {
            {{-0.5f, 0, 0.5f},  {255, 255, 255, 255}, {0, 0},             up},
            {{0.5f, 0, 0.5f},   {255, 255, 255, 255}, {uvScale, 0},       up},
            {{0.5f, 0, -0.5f},  {255, 255, 255, 255}, {uvScale, uvScale}, up},
            {{-0.5f, 0, -0.5f}, {255, 255, 255, 255}, {0, uvScale},       up},
        };
        return new Mesh(vertices, {0, 1, 2, 0, 2, 3});
    }

    Mesh* deserialize(const nlohmann::json& data, const std::string& assetName) {
        if (data.is_string()) return loadOBJ(data.get<std::string>());   // short form: a path

        if (!data.is_object()) fail("Mesh '" + assetName + "' must be a file path or an object with a \"type\".");
        const std::string context = "mesh '" + assetName + "'";
        const std::string type = requireField(data, "type", context).get<std::string>();

        if (type == "obj")    return loadOBJ(requireField(data, "file", context).get<std::string>());
        if (type == "sphere") return sphere(data.value("segments", 32), data.value("rings", 16));
        if (type == "plane")  return plane(data.value("uvScale", 1.0f));
        failUnknownType("mesh type", type, {"obj", "plane", "sphere"});
    }
}