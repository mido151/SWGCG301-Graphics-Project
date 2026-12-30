#include "input.hpp"

#include <GLFW/glfw3.h>

#include "application.hpp"

namespace our {

    void Input::attach(GLFWwindow* w) {
        window = w;
        // GLFW only reports the scroll wheel through a callback. The window's "user pointer" is
        // the Application (set in Application::createWindow), so we can reach this Input object.
        glfwSetScrollCallback(window, [](GLFWwindow* win, double x, double y) {
            auto* app = static_cast<Application*>(glfwGetWindowUserPointer(win));
            if (app) app->getInput().addScroll(x, y);
        });
    }

    void Input::beginFrame() {
        keysBefore = keysNow;
        buttonsBefore = buttonsNow;
        // GLFW key codes start at 32 (space); the codes below that are unused.
        for (int key = 32; key < KEY_COUNT; ++key) keysNow[key] = glfwGetKey(window, key) == GLFW_PRESS;
        for (int b = 0; b < BUTTON_COUNT; ++b) buttonsNow[b] = glfwGetMouseButton(window, b) == GLFW_PRESS;

        double x, y;
        glfwGetCursorPos(window, &x, &y);
        glm::vec2 position{float(x), float(y)};
        mouseDelta = ignoreMouseFrames > 0 ? glm::vec2(0.0f) : position - mousePosition;
        mousePosition = position;
        if (ignoreMouseFrames > 0) --ignoreMouseFrames;

        scrollDelta = scrollAccumulated;     // everything scrolled since the last frame
        scrollAccumulated = glm::vec2(0.0f);
    }

    static bool validKey(int key, int count) { return key >= 0 && key < count; }

    bool Input::isKeyDown(int key) const { return validKey(key, KEY_COUNT) && keysNow[key]; }
    bool Input::wasKeyPressed(int key) const { return validKey(key, KEY_COUNT) && keysNow[key] && !keysBefore[key]; }
    bool Input::wasKeyReleased(int key) const { return validKey(key, KEY_COUNT) && !keysNow[key] && keysBefore[key]; }

    bool Input::isMouseButtonDown(int b) const { return validKey(b, BUTTON_COUNT) && buttonsNow[b]; }
    bool Input::wasMouseButtonPressed(int b) const { return validKey(b, BUTTON_COUNT) && buttonsNow[b] && !buttonsBefore[b]; }

    void Input::setCursorLocked(bool locked) {
        if (!window || locked == cursorLocked) return;
        cursorLocked = locked;
        glfwSetInputMode(window, GLFW_CURSOR, locked ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);
        ignoreMouseFrames = 3;   // the cursor jumps when the mode changes; ignore that jump
    }
}
