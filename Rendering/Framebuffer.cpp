#include "Framebuffer.h"

#include <GLFW/glfw3.h>

Framebuffer::~Framebuffer() {
    release();
}

bool Framebuffer::resizeToWindow(GLFWwindow* window) {
    if (window == nullptr) {
        return false;
    }

    int framebufferWidth = 0;
    int framebufferHeight = 0;
    glfwGetFramebufferSize(window, &framebufferWidth, &framebufferHeight);
    if (framebufferWidth <= 0 || framebufferHeight <= 0) {
        return false;
    }

    if (framebufferWidth == width_ && framebufferHeight == height_) {
        return complete_;
    }

    return resize(
        static_cast<GLsizei>(framebufferWidth),
        static_cast<GLsizei>(framebufferHeight)
    );
}

bool Framebuffer::resize(GLsizei width, GLsizei height) {
    if (width <= 0 || height <= 0) {
        return false;
    }

    if (width == width_ && height == height_) {
        return complete_;
    }

    GLint previousDrawFramebuffer = 0;
    GLint previousReadFramebuffer = 0;
    GLint previousTexture = 0;
    GLint previousRenderbuffer = 0;
    // Resizing temporarily binds these objects; preserve the caller's OpenGL state around allocation.
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &previousDrawFramebuffer);
    glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &previousReadFramebuffer);
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &previousTexture);
    glGetIntegerv(GL_RENDERBUFFER_BINDING, &previousRenderbuffer);

    if (framebufferId_ == 0) {
        glGenFramebuffers(1, &framebufferId_);
        glGenTextures(1, &colorTextureId_);
        glGenRenderbuffers(1, &depthRenderbufferId_);
    }

    if (framebufferId_ == 0 || colorTextureId_ == 0 || depthRenderbufferId_ == 0) {
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, static_cast<GLuint>(previousDrawFramebuffer));
        glBindFramebuffer(GL_READ_FRAMEBUFFER, static_cast<GLuint>(previousReadFramebuffer));
        glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(previousTexture));
        glBindRenderbuffer(GL_RENDERBUFFER, static_cast<GLuint>(previousRenderbuffer));
        release();
        return false;
    }

    glBindFramebuffer(GL_FRAMEBUFFER, framebufferId_);

    // Reallocate storage on the existing attachment names so resizing does not create duplicate GPU objects.
    glBindTexture(GL_TEXTURE_2D, colorTextureId_);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(
        GL_TEXTURE_2D,
        0,
        GL_RGBA8,
        width,
        height,
        0,
        GL_RGBA,
        GL_UNSIGNED_BYTE,
        nullptr
    );
    glFramebufferTexture2D(
        GL_FRAMEBUFFER,
        GL_COLOR_ATTACHMENT0,
        GL_TEXTURE_2D,
        colorTextureId_,
        0
    );

    glBindRenderbuffer(GL_RENDERBUFFER, depthRenderbufferId_);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, width, height);
    glFramebufferRenderbuffer(
        GL_FRAMEBUFFER,
        GL_DEPTH_ATTACHMENT,
        GL_RENDERBUFFER,
        depthRenderbufferId_
    );

    const GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    complete_ = status == GL_FRAMEBUFFER_COMPLETE;
    width_ = width;
    height_ = height;

    // Restore separate read/draw bindings, plus texture and renderbuffer bindings, before returning.
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, static_cast<GLuint>(previousDrawFramebuffer));
    glBindFramebuffer(GL_READ_FRAMEBUFFER, static_cast<GLuint>(previousReadFramebuffer));
    glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(previousTexture));
    glBindRenderbuffer(GL_RENDERBUFFER, static_cast<GLuint>(previousRenderbuffer));

    return complete_;
}

void Framebuffer::bind() const {
    glBindFramebuffer(GL_FRAMEBUFFER, framebufferId_);
}

void Framebuffer::unbind() {
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

bool Framebuffer::isComplete() const {
    return complete_;
}

GLuint Framebuffer::getFramebufferId() const {
    return framebufferId_;
}

GLuint Framebuffer::getColorTextureId() const {
    return colorTextureId_;
}

GLsizei Framebuffer::getWidth() const {
    return width_;
}

GLsizei Framebuffer::getHeight() const {
    return height_;
}

void Framebuffer::release() {
    if (depthRenderbufferId_ != 0) {
        glDeleteRenderbuffers(1, &depthRenderbufferId_);
        depthRenderbufferId_ = 0;
    }
    if (colorTextureId_ != 0) {
        glDeleteTextures(1, &colorTextureId_);
        colorTextureId_ = 0;
    }
    if (framebufferId_ != 0) {
        glDeleteFramebuffers(1, &framebufferId_);
        framebufferId_ = 0;
    }
    width_ = 0;
    height_ = 0;
    complete_ = false;
}
