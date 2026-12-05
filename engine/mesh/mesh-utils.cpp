#include "mesh-utils.hpp"

#include <cmath>
#include <filesystem>
#include <initializer_list>
#include <map>
#include <tuple>

#include <glm/gtc/constants.hpp>

#include "../common/errors.hpp"

// tinyobjloader's function bodies are compiled once in Hesham's
// vendor/tinyobjloader/tiny_obj_loader.cpp, so here we only include the declarations.
#include <tiny_obj_loader.h>

namespace our::mesh_utils {

    namespace {
        constexpr float TANGENT_EPSILON = 1e-8f;

        bool finite(const glm::vec2& value) {
            return std::isfinite(value.x) && std::isfinite(value.y);
        }

        bool finite(const glm::vec3& value) {
            return std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z);
        }

        struct TangentAccumulation {
            glm::vec3 tangent{0.0f};
            glm::vec3 bitangent{0.0f};
        };

        void computeTangents(std::vector<Vertex>& vertices, const std::vector<GLuint>& elements,
                             const std::vector<bool>& hasTexCoords, const std::vector<bool>& hasNormals) {
            std::vector<TangentAccumulation> accumulated(vertices.size());

            // Tinyobjloader triangulates faces, so every complete group of three indices is a triangle.
            // Triangles without UVs, normals, finite inputs, or a usable UV determinant cannot define
            // a reliable tangent frame and are skipped rather than assigned invented directions.
            for (size_t triangle = 0; triangle + 2 < elements.size(); triangle += 3) {
                const GLuint i0 = elements[triangle + 0];
                const GLuint i1 = elements[triangle + 1];
                const GLuint i2 = elements[triangle + 2];
                if (i0 >= vertices.size() || i1 >= vertices.size() || i2 >= vertices.size() ||
                    i0 >= hasTexCoords.size() || i1 >= hasTexCoords.size() || i2 >= hasTexCoords.size() ||
                    i0 >= hasNormals.size() || i1 >= hasNormals.size() || i2 >= hasNormals.size() ||
                    !hasTexCoords[i0] || !hasTexCoords[i1] || !hasTexCoords[i2] ||
                    !hasNormals[i0] || !hasNormals[i1] || !hasNormals[i2]) {
                    continue;
                }

                const Vertex& v0 = vertices[i0];
                const Vertex& v1 = vertices[i1];
                const Vertex& v2 = vertices[i2];
                if (!finite(v0.position) || !finite(v1.position) || !finite(v2.position) ||
                    !finite(v0.texCoord) || !finite(v1.texCoord) || !finite(v2.texCoord) ||
                    !finite(v0.normal) || !finite(v1.normal) || !finite(v2.normal)) {
                    continue;
                }

                const glm::vec3 edge1 = v1.position - v0.position;
                const glm::vec3 edge2 = v2.position - v0.position;
                const glm::vec2 uv1 = v1.texCoord - v0.texCoord;
                const glm::vec2 uv2 = v2.texCoord - v0.texCoord;
                const float determinant = uv1.x * uv2.y - uv1.y * uv2.x;
                if (!std::isfinite(determinant) || std::abs(determinant) <= TANGENT_EPSILON) continue;

                const float reciprocal = 1.0f / determinant;
                const glm::vec3 tangent = (edge1 * uv2.y - edge2 * uv1.y) * reciprocal;
                const glm::vec3 bitangent = (edge2 * uv1.x - edge1 * uv2.x) * reciprocal;
                if (!finite(tangent) || !finite(bitangent) ||
                    glm::dot(tangent, tangent) <= TANGENT_EPSILON ||
                    glm::dot(bitangent, bitangent) <= TANGENT_EPSILON) {
                    continue;
                }

                for (GLuint index : {i0, i1, i2}) {
                    accumulated[index].tangent += tangent;
                    accumulated[index].bitangent += bitangent;
                }
            }

            // Gram-Schmidt makes each usable tangent unit length and perpendicular to its normal.
            // A zero vec4 is the explicit fallback for vertices lacking a valid tangent frame.
            for (size_t i = 0; i < vertices.size(); ++i) {
                vertices[i].tangent = glm::vec4(0.0f);
                if (i >= hasNormals.size() || !hasNormals[i] || !finite(vertices[i].normal) ||
                    !finite(accumulated[i].tangent) || !finite(accumulated[i].bitangent)) {
                    continue;
                }

                const float normalLength2 = glm::dot(vertices[i].normal, vertices[i].normal);
                if (!std::isfinite(normalLength2) || normalLength2 <= TANGENT_EPSILON) continue;
                const glm::vec3 normal = vertices[i].normal / std::sqrt(normalLength2);
                glm::vec3 tangent = accumulated[i].tangent - normal * glm::dot(normal, accumulated[i].tangent);
                const float tangentLength2 = glm::dot(tangent, tangent);
                if (!finite(tangent) || !std::isfinite(tangentLength2) || tangentLength2 <= TANGENT_EPSILON) continue;
                tangent /= std::sqrt(tangentLength2);

                const float orientation = glm::dot(glm::cross(normal, tangent), accumulated[i].bitangent);
                if (!std::isfinite(orientation) || std::abs(orientation) <= TANGENT_EPSILON) continue;
                // The sign records whether the UV mapping flips the bitangent relative to cross(N, T).
                vertices[i].tangent = glm::vec4(tangent, orientation < 0.0f ? -1.0f : 1.0f);
            }
        }

        void computeTangents(std::vector<Vertex>& vertices, const std::vector<GLuint>& elements) {
            std::vector<bool> hasTexCoords(vertices.size(), true);
            std::vector<bool> hasNormals(vertices.size(), true);
            computeTangents(vertices, elements, hasTexCoords, hasNormals);
        }
    }

    OBJMeshData loadOBJData(const std::string& filePath) {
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

        OBJMeshData data;
        std::vector<bool> hasTexCoords;
        std::vector<bool> hasNormals;

        // In an OBJ file, a face corner is "position index / uv index / normal index".
        // The same corner is shared by several triangles, so we keep a map from that index
        // triple to the vertex we already created. This avoids duplicate vertices.
        std::map<std::tuple<int, int, int>, GLuint> seen;

        for (const auto& shape : shapes) {
            for (const auto& index : shape.mesh.indices) {   // tinyobj already split faces into triangles
                auto key = std::make_tuple(index.vertex_index, index.texcoord_index, index.normal_index);
                auto it = seen.find(key);
                if (it != seen.end()) { data.elements.push_back(it->second); continue; }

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

                GLuint newIndex = static_cast<GLuint>(data.vertices.size());
                data.vertices.push_back(v);
                hasTexCoords.push_back(index.texcoord_index >= 0);
                hasNormals.push_back(index.normal_index >= 0);
                seen[key] = newIndex;
                data.elements.push_back(newIndex);
            }
        }

        if (data.elements.empty()) fail("OBJ '" + filePath + "' has no triangles.");
        computeTangents(data.vertices, data.elements, hasTexCoords, hasNormals);
        return data;
    }

    Mesh* loadOBJ(const std::string& filePath) {
        OBJMeshData data = loadOBJData(filePath);
        return new Mesh(data.vertices, data.elements);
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
        computeTangents(vertices, elements);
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
        std::vector<GLuint> elements = {0, 1, 2, 0, 2, 3};
        computeTangents(vertices, elements);
        return new Mesh(vertices, elements);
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
