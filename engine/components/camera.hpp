#pragma once
// ---------------------------------------------------------------------------------------------
// camera.hpp  -- MINIMAL VERSION written by Rahma so the forward renderer (tasks 41-48) and the
// test scenes can be built and tested. Hesham owns this component (tasks 37, 38): replace or
// extend this file freely, but please keep these names, because the renderer uses them:
//     CameraComponent, getViewMatrix(), getProjectionMatrix(glm::ivec2 viewportSize)
//
// The camera looks down its entity's local -Z axis, with +Y as up (the OpenGL convention).
//
// Scene file:
//   { "type": "Camera", "cameraType": "perspective", "fovY": 60, "near": 0.1, "far": 100 }
//   { "type": "Camera", "cameraType": "orthographic", "orthoHeight": 10, "near": 0.1, "far": 100 }
// ---------------------------------------------------------------------------------------------

#include <glm/glm.hpp>

#include "../ecs/component.hpp"

namespace our {

    enum class CameraType { Perspective, Orthographic };

    class CameraComponent : public Component {
    public:
        CameraType cameraType = CameraType::Perspective;
        float fovY = 60.0f;                 // vertical field of view in degrees (also degrees in JSON)
        float orthoHeight = 10.0f;          // world units visible from bottom to top (orthographic)
        float nearPlane = 0.1f, farPlane = 100.0f;   // "near" / "far" in the file (not member names: windows.h defines near/far macros)

        void deserialize(const nlohmann::json& data) override;

        // World space -> camera space. Built from the owner's local-to-world matrix, so a camera
        // that is a child of another entity follows it.
        glm::mat4 getViewMatrix() const;

        // Camera space -> clip space. viewportSize is in pixels; it gives the aspect ratio, so
        // the picture does not stretch when the window is resized.
        glm::mat4 getProjectionMatrix(glm::ivec2 viewportSize) const;
        glm::mat4 getProjectionMatrix(float aspectRatio) const;

        // Clip-space transform for world-space points: projection * view.
        glm::mat4 getViewProjectionMatrix(glm::ivec2 viewportSize) const;
        glm::mat4 getViewProjectionMatrix(float aspectRatio) const;

        CameraType getCameraType() const { return cameraType; }
        float getFieldOfViewDegrees() const { return fovY; }
        float getOrthographicHeight() const { return orthoHeight; }
        float getNearPlane() const { return nearPlane; }
        float getFarPlane() const { return farPlane; }

    private:
        void validateProjectionParameters() const;
    };
}
