#pragma once

#include <glad/gl.h>

class FullscreenTriangle {
public:
    FullscreenTriangle() = default;
    ~FullscreenTriangle();

    FullscreenTriangle(const FullscreenTriangle&) = delete;
    FullscreenTriangle& operator=(const FullscreenTriangle&) = delete;

    // Call after an OpenGL context is current. Repeated calls do not allocate again.
    bool init();
    void draw() const;

private:
    void release();

    GLuint vao_ = 0;
    GLuint vbo_ = 0;
};
