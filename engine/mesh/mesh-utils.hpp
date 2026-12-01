#pragma once
// mesh-utils.hpp  (Nour - tasks 24, 25, 49: OBJ loading, mesh deserialization, sky sphere)

#include <string>
#include <glm/glm.hpp>
#include <nlohmann/json.hpp>
#include "mesh.hpp"

namespace our::mesh_utils {

    // Task 24: loads a Wavefront .obj file (positions, uvs, normals, vertex colors).
    Mesh* loadOBJ(const std::string& filePath);

    // A UV sphere of radius 1 centered at the origin, faces pointing OUT (counter-clockwise from
    // outside). Used for the sky (task 49). Segments = slices around, rings = slices top to bottom.
    Mesh* sphere(int segments = 32, int rings = 16);

    // A flat 1x1 square on the XZ plane (y = 0), facing up. uvScale repeats the texture.
    Mesh* plane(float uvScale = 1.0f);

    // Task 25: builds a mesh from its scene-file entry. Two forms:
    //   "crystal": "assets/models/crystal.obj"                  (an OBJ file)
    //   "ground":  { "type": "plane", "uvScale": 8 }            (generated)
    //   "ball":    { "type": "sphere", "segments": 32, "rings": 16 }
    //   "rock":    { "type": "obj", "file": "assets/models/rock.obj" }
    Mesh* deserialize(const nlohmann::json& data, const std::string& assetName);
}