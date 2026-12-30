#pragma once
// ---------------------------------------------------------------------------------------------
// input.hpp  (Mohamed - keyboard and mouse input for systems)
//
// GLFW tells us "the key is down now". Games also need "the key was pressed THIS frame"
// (to react once per press) and "how far did the mouse move this frame" (for mouse look).
// The Application calls beginFrame() once per frame, before the systems run.
//
//   input.isKeyDown(GLFW_KEY_W)          held down (move every frame)
//   input.wasKeyPressed(GLFW_KEY_SPACE)  went down this frame (jump once)
//   input.getMouseDelta()                pixels moved since the last frame
//   input.getScrollDelta()               wheel movement this frame
//   input.setCursorLocked(true)          hide the cursor and keep it in the window (mouse look)
// ---------------------------------------------------------------------------------------------

#include <array>

#include <glm/glm.hpp>

struct GLFWwindow;

namespace our {

    class Input {
        GLFWwindow* window = nullptr;
        static constexpr int KEY_COUNT = 349;            // GLFW_KEY_LAST + 1
        static constexpr int BUTTON_COUNT = 8;           // GLFW_MOUSE_BUTTON_LAST + 1
        std::array<bool, KEY_COUNT> keysNow{}, keysBefore{};
        std::array<bool, BUTTON_COUNT> buttonsNow{}, buttonsBefore{};
        glm::vec2 mousePosition{0.0f}, mouseDelta{0.0f};
        glm::vec2 scrollAccumulated{0.0f}, scrollDelta{0.0f};
        int ignoreMouseFrames = 3;                     // the cursor jumps when the window opens or is locked; skip those frames
        bool cursorLocked = false;

        friend class Application;
        void attach(GLFWwindow* window);                 // installs the scroll callback
        void beginFrame();                               // reads the keys/mouse for this frame
        void addScroll(double x, double y) { scrollAccumulated += glm::vec2(float(x), float(y)); }

    public:
        bool isKeyDown(int key) const;
        bool wasKeyPressed(int key) const;               // down now, up last frame
        bool wasKeyReleased(int key) const;              // up now, down last frame

        bool isMouseButtonDown(int button) const;
        bool wasMouseButtonPressed(int button) const;

        glm::vec2 getMousePosition() const { return mousePosition; }   // pixels, origin top-left
        glm::vec2 getMouseDelta() const { return mouseDelta; }
        glm::vec2 getScrollDelta() const { return scrollDelta; }

        void setCursorLocked(bool locked);
        bool isCursorLocked() const { return cursorLocked; }
    };
}
