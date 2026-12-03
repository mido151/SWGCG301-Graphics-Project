#pragma once

#include <glad/gl.h>

struct GLFWwindow;

class Framebuffer {
public:
    Framebuffer() = default;
    ~Framebuffer();

    Framebuffer(const Framebuffer&) = delete;
    Framebuffer& operator=(const Framebuffer&) = delete;

    // Creates the attachments on first use and updates them when dimensions change.
    // Invalid dimensions return false and leave the current attachments unchanged.
    bool resize(GLsizei width, GLsizei height);

    // Reads framebuffer pixel dimensions from GLFW. Returns false while minimized
    // or if attachment allocation/completeness fails. Does not change glViewport.
    bool resizeToWindow(GLFWwindow* window);

    void bind() const;
    static void unbind();

    bool isComplete() const;
    GLuint getFramebufferId() const;
    GLuint getColorTextureId() const;
    GLsizei getWidth() const;
    GLsizei getHeight() const;

private:
    void release();

    GLuint framebufferId_ = 0;
    GLuint colorTextureId_ = 0;
    GLuint depthRenderbufferId_ = 0;
    GLsizei width_ = 0;
    GLsizei height_ = 0;
    bool complete_ = false;
};
