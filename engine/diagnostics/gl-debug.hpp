#pragma once
// ---------------------------------------------------------------------------------------------
// gl-debug.hpp  (Nour - task 82: OpenGL debug callback and error checks)
//
// Two tools:
//  1) enableGLDebugOutput(): asks the driver to call us whenever something is wrong
//     (invalid enum, wrong buffer, performance warnings...). Needs OpenGL 4.3 or the
//     GL_KHR_debug extension; almost every desktop driver has it. Our glad was generated for
//     plain 3.3, so we load the function by hand.
//  2) GL_CHECK(statement): runs one OpenGL call and then checks glGetError(). Works everywhere.
//     Use it while hunting a bug, e.g.  GL_CHECK(glDrawElements(...));
// ---------------------------------------------------------------------------------------------

#include <glad/gl.h>

namespace our {

    // Call once, right after gladLoadGL(). Returns false if the driver has no debug output
    // (then use GL_CHECK instead). Create the window with GLFW_OPENGL_DEBUG_CONTEXT = true
    // to get the most messages.
    bool enableGLDebugOutput();

    // Prints every pending glGetError() with the file/line it came from. Returns true if there was none.
    bool checkGLErrors(const char* statement, const char* file, int line);
}

#ifdef NDEBUG
    #define GL_CHECK(statement) statement
#else
    #define GL_CHECK(statement) do { statement; our::checkGLErrors(#statement, __FILE__, __LINE__); } while (0)
#endif