#pragma once
// ---------------------------------------------------------------------------------------------
// mesh.hpp  (Nour - task 23: Mesh = VBO + EBO + VAO + attributes)
//
//   VBO: the vertices (position, color, uv, normal, tangent) on the GPU
//   EBO: the indices; 3 indices = 1 triangle, so shared corners are stored once
//   VAO: remembers which buffers are used and how to read each attribute from the VBO
// After construction, drawing is just: mesh->draw();
// ---------------------------------------------------------------------------------------------

#include <cstddef>   // offsetof
#include <vector>

#include <glad/gl.h>

#include "vertex.hpp"
#include "../diagnostics/gpu-counter.hpp"

namespace our {

    class Mesh {
        GLuint VBO = 0, EBO = 0, VAO = 0;
        GLsizei elementCount = 0;

    public:
        Mesh(const std::vector<Vertex>& vertices, const std::vector<GLuint>& elements) {
            elementCount = static_cast<GLsizei>(elements.size());

            glGenVertexArrays(1, &VAO);
            glBindVertexArray(VAO);   // everything below is recorded in this VAO

            glGenBuffers(1, &VBO);
            glBindBuffer(GL_ARRAY_BUFFER, VBO);
            glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(Vertex), vertices.data(), GL_STATIC_DRAW);

            // Tell OpenGL where each attribute is inside one Vertex.
            // (attribute, component count, type, normalize?, stride = size of a whole vertex, offset)
            glEnableVertexAttribArray(attrib::POSITION);
            glVertexAttribPointer(attrib::POSITION, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, position));
            glEnableVertexAttribArray(attrib::COLOR);
            glVertexAttribPointer(attrib::COLOR, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(Vertex), (void*)offsetof(Vertex, color));
            glEnableVertexAttribArray(attrib::TEX_COORD);
            glVertexAttribPointer(attrib::TEX_COORD, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, texCoord));
            glEnableVertexAttribArray(attrib::NORMAL);
            glVertexAttribPointer(attrib::NORMAL, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, normal));
            glEnableVertexAttribArray(attrib::TANGENT);
            glVertexAttribPointer(attrib::TANGENT, 4, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, tangent));

            // The EBO binding is stored in the VAO, so bind it while the VAO is bound.
            glGenBuffers(1, &EBO);
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO);
            glBufferData(GL_ELEMENT_ARRAY_BUFFER, elements.size() * sizeof(GLuint), elements.data(), GL_STATIC_DRAW);

            glBindVertexArray(0);     // unbind the VAO first, so the EBO stays attached to it
            GPUCounter::meshes++;
        }

        ~Mesh() {
            glDeleteVertexArrays(1, &VAO);
            glDeleteBuffers(1, &VBO);
            glDeleteBuffers(1, &EBO);
            GPUCounter::meshes--;
        }

        Mesh(const Mesh&) = delete;
        Mesh& operator=(const Mesh&) = delete;

        void draw() const {
            glBindVertexArray(VAO);
            glDrawElements(GL_TRIANGLES, elementCount, GL_UNSIGNED_INT, nullptr);
            glBindVertexArray(0);
        }

        // Read-only VAO name for renderer diagnostics and validating the configured attributes.
        GLuint getVertexArrayId() const { return VAO; }
    };
}
