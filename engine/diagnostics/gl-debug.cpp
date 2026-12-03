#include "gl-debug.hpp"

#include <cstdio>
#include <cstring>

#include <GLFW/glfw3.h>   // glfwGetProcAddress: load the debug function by hand

// Our glad was generated for plain OpenGL 3.3, so the KHR_debug constants are not in gl.h.
// These values come from the OpenGL registry (they are the same for KHR_debug, ARB_debug_output and 4.3).
#ifndef GL_DEBUG_OUTPUT
    #define GL_DEBUG_OUTPUT                 0x92E0
#endif
#ifndef GL_DEBUG_OUTPUT_SYNCHRONOUS
    #define GL_DEBUG_OUTPUT_SYNCHRONOUS     0x8242
#endif
#define OUR_GL_DEBUG_SOURCE_API             0x8246
#define OUR_GL_DEBUG_SOURCE_WINDOW_SYSTEM   0x8247
#define OUR_GL_DEBUG_SOURCE_SHADER_COMPILER 0x8248
#define OUR_GL_DEBUG_SOURCE_THIRD_PARTY     0x8249
#define OUR_GL_DEBUG_SOURCE_APPLICATION     0x824A
#define OUR_GL_DEBUG_TYPE_ERROR             0x824C
#define OUR_GL_DEBUG_TYPE_DEPRECATED        0x824D
#define OUR_GL_DEBUG_TYPE_UNDEFINED         0x824E
#define OUR_GL_DEBUG_TYPE_PORTABILITY       0x824F
#define OUR_GL_DEBUG_TYPE_PERFORMANCE       0x8250
#define OUR_GL_DEBUG_SEVERITY_HIGH          0x9146
#define OUR_GL_DEBUG_SEVERITY_MEDIUM        0x9147
#define OUR_GL_DEBUG_SEVERITY_LOW           0x9148
#define OUR_GL_DEBUG_SEVERITY_NOTIFICATION  0x826B

namespace our {

    namespace {
        using DebugMessageCallbackFn = void (GLAD_API_PTR*)(GLDEBUGPROC callback, const void* userParam);

        const char* sourceName(GLenum source) {
            switch (source) {
                case OUR_GL_DEBUG_SOURCE_API:             return "API";
                case OUR_GL_DEBUG_SOURCE_WINDOW_SYSTEM:   return "window system";
                case OUR_GL_DEBUG_SOURCE_SHADER_COMPILER: return "shader compiler";
                case OUR_GL_DEBUG_SOURCE_THIRD_PARTY:     return "third party";
                case OUR_GL_DEBUG_SOURCE_APPLICATION:     return "application";
                default:                                  return "other";
            }
        }

        const char* typeName(GLenum type) {
            switch (type) {
                case OUR_GL_DEBUG_TYPE_ERROR:       return "ERROR";
                case OUR_GL_DEBUG_TYPE_DEPRECATED:  return "deprecated";
                case OUR_GL_DEBUG_TYPE_UNDEFINED:   return "undefined behavior";
                case OUR_GL_DEBUG_TYPE_PORTABILITY: return "portability";
                case OUR_GL_DEBUG_TYPE_PERFORMANCE: return "performance";
                default:                            return "other";
            }
        }

        const char* severityName(GLenum severity) {
            switch (severity) {
                case OUR_GL_DEBUG_SEVERITY_HIGH:   return "high";
                case OUR_GL_DEBUG_SEVERITY_MEDIUM: return "medium";
                case OUR_GL_DEBUG_SEVERITY_LOW:    return "low";
                default:                           return "info";
            }
        }

        void GLAD_API_PTR onGLDebugMessage(GLenum source, GLenum type, GLuint id, GLenum severity,
                                          GLsizei /*length*/, const GLchar* message, const void* /*userParam*/) {
            // Notifications ("buffer will use video memory"...) are only noise.
            if (severity == OUR_GL_DEBUG_SEVERITY_NOTIFICATION) return;
            std::fprintf(stderr, "[gl] %s (%s, severity %s, id %u): %s\n",
                         typeName(type), sourceName(source), severityName(severity), id, message);
        }

        bool hasExtension(const char* name) {
            GLint count = 0;
            glGetIntegerv(GL_NUM_EXTENSIONS, &count);
            for (GLint i = 0; i < count; ++i) {
                const char* extension = reinterpret_cast<const char*>(glGetStringi(GL_EXTENSIONS, static_cast<GLuint>(i)));
                if (extension && std::strcmp(extension, name) == 0) return true;
            }
            return false;
        }

        const char* errorName(GLenum error) {
            switch (error) {
                case GL_INVALID_ENUM:                  return "GL_INVALID_ENUM";
                case GL_INVALID_VALUE:                 return "GL_INVALID_VALUE";
                case GL_INVALID_OPERATION:             return "GL_INVALID_OPERATION";
                case GL_INVALID_FRAMEBUFFER_OPERATION: return "GL_INVALID_FRAMEBUFFER_OPERATION";
                case GL_OUT_OF_MEMORY:                 return "GL_OUT_OF_MEMORY";
                default:                               return "unknown GL error";
            }
        }
    }

    bool enableGLDebugOutput() {
        GLint major = 0, minor = 0;
        glGetIntegerv(GL_MAJOR_VERSION, &major);
        glGetIntegerv(GL_MINOR_VERSION, &minor);
        const bool core43 = major > 4 || (major == 4 && minor >= 3);

        DebugMessageCallbackFn debugMessageCallback = nullptr;
        if (core43 || hasExtension("GL_KHR_debug")) {
            debugMessageCallback = reinterpret_cast<DebugMessageCallbackFn>(glfwGetProcAddress("glDebugMessageCallback"));
        }
        if (!debugMessageCallback && hasExtension("GL_ARB_debug_output")) {
            debugMessageCallback = reinterpret_cast<DebugMessageCallbackFn>(glfwGetProcAddress("glDebugMessageCallbackARB"));
        }
        if (!debugMessageCallback) {
            std::printf("[gl] debug output is not supported by this driver; use GL_CHECK(...) instead.\n");
            return false;
        }

        glEnable(GL_DEBUG_OUTPUT);
        // Synchronous: the callback runs inside the GL call that caused the problem, so a
        // breakpoint in onGLDebugMessage shows the guilty line in the call stack.
        glEnable(GL_DEBUG_OUTPUT_SYNCHRONOUS);
        debugMessageCallback(onGLDebugMessage, nullptr);
        glGetError();   // glEnable(GL_DEBUG_OUTPUT) is unknown to some ARB-only drivers; drop that error
        std::printf("[gl] debug output enabled.\n");
        return true;
    }

    bool checkGLErrors(const char* statement, const char* file, int line) {
        bool ok = true;
        for (GLenum error = glGetError(); error != GL_NO_ERROR; error = glGetError()) {
            std::fprintf(stderr, "[gl] %s after '%s' at %s:%d\n", errorName(error), statement, file, line);
            ok = false;
        }
        return ok;
    }
}
