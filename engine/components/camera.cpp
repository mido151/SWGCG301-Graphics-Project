#include "camera.hpp"

#include <glm/gtc/matrix_transform.hpp>

#include "../common/errors.hpp"
#include "../ecs/entity.hpp"

namespace our {

    void CameraComponent::deserialize(const nlohmann::json& data) {
        if (data.contains("cameraType")) {
            std::string type = data["cameraType"].get<std::string>();
            if (type == "perspective") cameraType = CameraType::Perspective;
            else if (type == "orthographic") cameraType = CameraType::Orthographic;
            else failUnknownType("camera type", type, {"orthographic", "perspective"});
        }
        if (data.contains("fovY")) fovY = glm::radians(data["fovY"].get<float>());
        orthoHeight = data.value("orthoHeight", orthoHeight);
        nearPlane = data.value("near", nearPlane);
        farPlane = data.value("far", farPlane);
    }

    glm::mat4 CameraComponent::getViewMatrix() const {
        glm::mat4 M = getOwner()->getLocalToWorldMatrix();
        glm::vec3 eye    = glm::vec3(M * glm::vec4(0, 0, 0, 1));    // camera position
        glm::vec3 center = glm::vec3(M * glm::vec4(0, 0, -1, 1));   // a point in front of it
        glm::vec3 up     = glm::normalize(glm::vec3(M * glm::vec4(0, 1, 0, 0)));   // a direction (w = 0)
        return glm::lookAt(eye, center, up);
    }

    glm::mat4 CameraComponent::getProjectionMatrix(glm::ivec2 viewportSize) const {
        float aspect = viewportSize.y > 0 ? float(viewportSize.x) / float(viewportSize.y) : 1.0f;
        if (cameraType == CameraType::Orthographic) {
            float halfH = orthoHeight * 0.5f, halfW = halfH * aspect;
            return glm::ortho(-halfW, halfW, -halfH, halfH, nearPlane, farPlane);
        }
        return glm::perspective(fovY, aspect, nearPlane, farPlane);
    }
}
