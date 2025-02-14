#include "Camera.hpp"

#include <glm/gtc/matrix_transform.hpp> // for lookAt, perspective, ortho

/* Setters ------------------------------------------------------------------ */

auto vxn::Camera::initOrientation(const glm::vec3 position,
                                  const glm::vec3 lookAtPnt,
                                  const glm::vec3 upVector) -> void {
    this->setPosition(position);
    this->setLookAtPoint(lookAtPnt);
    this->setUpVector(upVector);
}

auto vxn::Camera::initFrustum(const ProjectionType type, const float vFOV,
                              const float nearPlane, const float farPlane)
    -> void {
    this->setProjectionType(type);
    this->setVFOV(vFOV);
    this->setNearPlane(nearPlane);
    this->setFarPlane(farPlane);
}
auto vxn::Camera::initFrustum(const ProjectionType type, const float nearPlane,
                              const float farPlane) -> void {
    this->setProjectionType(type);
    this->setNearPlane(nearPlane);
    this->setFarPlane(farPlane);
}

auto vxn::Camera::setPosition(const glm::vec3 position) -> void {
    this->_pos = position;
    this->_orientationModified = true;
}

auto vxn::Camera::setLookAtPoint(const glm::vec3 lookAtPnt) -> void {
    this->_lookAtPnt = glm::normalize(lookAtPnt);
    this->_orientationModified = true;
}

auto vxn::Camera::setUpVector(const glm::vec3 upVector) -> void {
    this->_upVec = glm::normalize(upVector);
    this->_orientationModified = true;
}

auto vxn::Camera::setProjectionType(const ProjectionType type) -> void {
    this->_projectionType = type;
    this->_frustumModified = true;
}

auto vxn::Camera::setVFOV(const float vFOV) -> void {
    this->_vFOV = vFOV;
    this->_frustumModified = true;
}

auto vxn::Camera::setFramebufferDimensions(const uint32_t width,
                                           const uint32_t height) -> void {
    // only bother if it's changed
    if (width != this->_framebufferWidth ||
        height != this->_framebufferHeight) {
        this->_framebufferWidth = width;
        this->_framebufferHeight = height;
        this->_frustumModified = true;
    }
}

auto vxn::Camera::setNearPlane(const float nearPlane) -> void {
    this->_nearPlane = nearPlane;
    this->_frustumModified = true;
}

auto vxn::Camera::setFarPlane(const float farPlane) -> void {
    this->_farPlane = farPlane;
    this->_frustumModified = true;
}

/* Getters ------------------------------------------------------------------ */

auto vxn::Camera::getPosition() const -> glm::vec3 { return this->_pos; }

auto vxn::Camera::getLookAtPoint() const -> glm::vec3 {
    return this->_lookAtPnt;
}

auto vxn::Camera::getUpVector() const -> glm::vec3 { return this->_upVec; }

auto vxn::Camera::getProjectionType() const -> ProjectionType {
    return this->_projectionType;
}

auto vxn::Camera::getVFOV() const -> float { return this->_vFOV; }

auto vxn::Camera::getNearPlane() const -> float { return this->_nearPlane; }

auto vxn::Camera::getFarPlane() const -> float { return this->_farPlane; }

/* Virtual Default Behavior ------------------------------------------------- */

auto vxn::Camera::getViewTransform() -> glm::mat4 {
    // only recalculate view transform if we have to
    if (this->_orientationModified) {
        this->_viewTransform =
            glm::lookAtRH(this->_pos, this->_lookAtPnt, this->_upVec);

        this->_orientationModified = false;
    }

    return this->_viewTransform;
}

// auto vxn::Camera::getProjTransform(GLFWwindow* const window) -> glm::mat4 {
//     int framebufferWidth = 0, framebufferHeight = 0;
//     glfwGetFramebufferSize(window, &framebufferWidth, &framebufferHeight);
//
//     return this->getProjTransform(static_cast<uint32_t>(framebufferWidth),
//                                   static_cast<uint32_t>(framebufferHeight));
// }

auto vxn::Camera::getProjTransform(const uint32_t framebufferWidth,
                                   const uint32_t framebufferHeight)
    -> glm::mat4 {
    this->setFramebufferDimensions(framebufferWidth, framebufferHeight);

    // only recalculate projection transform if we have to
    if (this->_frustumModified) {
        const auto widthF = static_cast<float>(this->_framebufferWidth);
        const auto heightF = static_cast<float>(this->_framebufferHeight);

        switch (this->_projectionType) {
        case ProjectionType::PERSPECTIVE:
            this->_projectionTransform =
                glm::perspectiveRH_ZO(this->_vFOV, widthF / heightF,
                                      this->_nearPlane, this->_farPlane);
            break;
        case ProjectionType::ORTHOGRAPHIC:
            // const auto hw = widthF / 256.f;
            // const auto hh = heightF / 256.f;
            const auto hw = 1.f;
            const auto hh = 1.f;

            this->_projectionTransform = glm::orthoRH_ZO(
                -hw, hw, -hh, hh, this->_nearPlane, this->_farPlane);
            break;
        }

        this->_projectionTransform[1][1] *= -1; // fuck OpenGL fr

        this->_frustumModified = false;
    }

    return this->_projectionTransform;
}
