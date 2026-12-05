#include "camera.hpp"

#include <cmath>
#include <string>

#include <glm/gtc/matrix_inverse.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "../common/errors.hpp"
#include "../ecs/entity.hpp"

namespace our {

    static float readCameraNumber(const nlohmann::json& data, const char* key, float currentValue) {
        if (!data.contains(key)) return currentValue;
        if (!data[key].is_number()) {
            fail(std::string("Camera field '") + key + "' must be a number. Got: " + data[key].dump());
        }
        return data[key].get<float>();
    }

    static void validateCameraParameters(CameraType type, float fovY, float orthoHeight,
                                         float nearPlane, float farPlane) {
        if (type != CameraType::Perspective && type != CameraType::Orthographic) {
            fail("Camera type is invalid; expected Perspective or Orthographic.");
        }
        if (!std::isfinite(fovY) || fovY <= 0.0f || fovY >= 180.0f) {
            fail("Camera field 'fovY' must be finite and between 0 and 180 degrees (exclusive).");
        }
        if (!std::isfinite(orthoHeight) || orthoHeight <= 0.0f) {
            fail("Camera field 'orthoHeight' must be a finite positive number.");
        }
        if (!std::isfinite(nearPlane) || nearPlane <= 0.0f) {
            fail("Camera field 'near' must be a finite positive number.");
        }
        if (!std::isfinite(farPlane) || farPlane <= nearPlane) {
            fail("Camera field 'far' must be finite and greater than 'near'.");
        }
    }

    void CameraComponent::deserialize(const nlohmann::json& data) {
        if (!data.is_object()) {
            fail("A Camera component must be a JSON object. Got: " + data.dump());
        }

        CameraType newCameraType = cameraType;
        if (data.contains("cameraType")) {
            if (!data["cameraType"].is_string()) {
                fail("Camera field 'cameraType' must be 'perspective' or 'orthographic'.");
            }
            std::string type = data["cameraType"].get<std::string>();
            if (type == "perspective") newCameraType = CameraType::Perspective;
            else if (type == "orthographic") newCameraType = CameraType::Orthographic;
            else failUnknownType("camera type", type, {"orthographic", "perspective"});
        }
        const float newFovY = readCameraNumber(data, "fovY", fovY);
        const float newOrthoHeight = readCameraNumber(data, "orthoHeight", orthoHeight);
        const float newNearPlane = readCameraNumber(data, "near", nearPlane);
        const float newFarPlane = readCameraNumber(data, "far", farPlane);
        validateCameraParameters(newCameraType, newFovY, newOrthoHeight, newNearPlane, newFarPlane);

        cameraType = newCameraType;
        fovY = newFovY;
        orthoHeight = newOrthoHeight;
        nearPlane = newNearPlane;
        farPlane = newFarPlane;
    }

    glm::mat4 CameraComponent::getViewMatrix() const {
        const Entity* owner = getOwner();
        if (owner == nullptr) {
            fail("Camera view matrix requested before the Camera component was attached to an Entity.");
        }

        // Invert the full hierarchy transform so a camera child inherits its parents' motion.
        const glm::mat4 cameraWorld = owner->getLocalToWorldMatrix();
        const float determinant = glm::determinant(cameraWorld);
        if (!std::isfinite(determinant) || std::abs(determinant) <= 1e-8f) {
            fail("Camera Entity has a non-invertible world transform; its view matrix cannot be calculated.");
        }
        return glm::inverse(cameraWorld);
    }

    glm::mat4 CameraComponent::getProjectionMatrix(glm::ivec2 viewportSize) const {
        // Use framebuffer pixel dimensions; minimized/invalid sizes fall back to a safe square view.
        const float aspectRatio = viewportSize.x > 0 && viewportSize.y > 0
            ? static_cast<float>(viewportSize.x) / static_cast<float>(viewportSize.y)
            : 1.0f;
        return getProjectionMatrix(aspectRatio);
    }

    glm::mat4 CameraComponent::getProjectionMatrix(float aspectRatio) const {
        validateProjectionParameters();
        if (!std::isfinite(aspectRatio) || aspectRatio <= 0.0f) {
            aspectRatio = 1.0f;
        }

        if (cameraType == CameraType::Orthographic) {
            // Keep the configured vertical span fixed and derive horizontal span from the viewport.
            const float halfHeight = orthoHeight * 0.5f;
            const float halfWidth = halfHeight * aspectRatio;
            return glm::ortho(-halfWidth, halfWidth, -halfHeight, halfHeight, nearPlane, farPlane);
        }
        if (cameraType != CameraType::Perspective) {
            fail("Camera type is invalid; expected Perspective or Orthographic.");
        }
        // Scene FOV is authored in degrees while GLM expects radians.
        return glm::perspective(glm::radians(fovY), aspectRatio, nearPlane, farPlane);
    }

    glm::mat4 CameraComponent::getViewProjectionMatrix(glm::ivec2 viewportSize) const {
        return getProjectionMatrix(viewportSize) * getViewMatrix();
    }

    glm::mat4 CameraComponent::getViewProjectionMatrix(float aspectRatio) const {
        // Column-vector transforms apply view first, then projection.
        return getProjectionMatrix(aspectRatio) * getViewMatrix();
    }

    void CameraComponent::validateProjectionParameters() const {
        validateCameraParameters(cameraType, fovY, orthoHeight, nearPlane, farPlane);
    }
}
