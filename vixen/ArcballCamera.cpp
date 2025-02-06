#include "ArcballCamera.hpp"

#include <glm/gtc/matrix_transform.hpp> // for transpose
#include <glm/trigonometric.hpp>        // for sin, cos

namespace vxn {

auto ArcballCamera::registerCallbacks(GLFWwindow* const window) -> void {
    // TODO
}

auto ArcballCamera::rotate(const float dYaw, const float dPitch) -> void {
    this->setYaw(this->_theta + dYaw);
    this->setPitch(this->_phi + dPitch);

    // delta in theta angle = rotation about the up vector (yaw)
    const auto rotationYaw =
        glm::rotate(glm::mat4(1.f), -dYaw, this->getUpVector());
    // delta in phi angle = rotation about the right vector (pitch)
    const auto rotationPitch =
        glm::rotate(glm::mat4(1.f), -dPitch, this->getRightVector());

    // adjust by lookat point, do rotations about unit vectors, adjust back
    this->setPosition(this->_pos - this->_center);
    this->setPosition(rotationYaw * rotationPitch * glm::vec4(this->_pos, 1.f));
    this->setPosition(this->_pos + this->_center);
}

auto ArcballCamera::zoom(const float zoomFactor) -> void {
    // TODO
}

auto ArcballCamera::initOrientation(const glm::vec3 center,
                                    const float radius /*= 1.f*/,
                                    const float yaw /* = 0.f*/,
                                    const float pitch /*= 0.f*/) -> void {
    this->setCenter(center);
    this->setRadius(radius);
    this->setYaw(yaw);
    this->setPitch(pitch);
}

/* Getters ------------------------------------------------------------------ */

auto ArcballCamera::getRightVector() const -> glm::vec3 {
    return glm::normalize(glm::transpose(this->_viewTransform)[0]); // x column
}

/* Setters ------------------------------------------------------------------ */

auto ArcballCamera::setCenter(const glm::vec3 center) -> void {
    this->_center = center;
    this->_orientationModified = true;
}

auto ArcballCamera::setRadius(const float radius) -> void {
    this->_radius = glm::clamp(radius, this->_nearPlane, this->_farPlane);
    this->_orientationModified = true;
}

auto ArcballCamera::setYaw(const float yaw) -> void {
    this->_theta = yaw;

    // keep it in bounds (wrap)
    while (this->_theta < 0.f) {
        this->_theta += glm::tau<float>();
    }
    while (this->_theta > glm::tau<float>()) {
        this->_theta -= glm::tau<float>();
    }

    this->_orientationModified = true;
}

auto ArcballCamera::setPitch(const float pitch) -> void {
    this->_phi = glm::clamp(pitch, 0.f, glm::pi<float>());
    this->_orientationModified = true;
}

} // namespace vxn
