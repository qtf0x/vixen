#include "ArcballCam.hpp"

#include <glm/common.hpp>               // for clamp
#include <glm/gtc/matrix_transform.hpp> // for lookat
#include <glm/trigonometric.hpp>        // for sin, cos, etc.

// *****************************************************************************
// Public

namespace vxn {

ArcballCam::ArcballCam(const glm::vec3 initPos, const glm::vec3 initLookAt,
                       const glm::vec3 initUpVec)
    : _position(initPos), _lookAtPoint(initLookAt), _upVector(initUpVec) {
    this->recomputeOrientation();
}

void ArcballCam::init(const glm::vec3 initPos, const glm::vec3 initLookAt,
                      const glm::vec3 initUpVec) {
    this->_position = initPos;
    this->_lookAtPoint = initLookAt;
    this->_upVector = initUpVec;

    this->recomputeOrientation();
}

void ArcballCam::rotate(const float dTheta, const float dPhi) {
    this->_theta += dTheta;
    this->_phi += dPhi;
    this->_phi = glm::clamp(this->_phi, 1E-3f, glm::pi<float>() - 1E-3f);

    // delta in theta angle = rotation about the up vector (yaw)
    const auto rotationYaw =
        glm::rotate(glm::mat4(1.f), -dTheta, this->getUpVector());
    // delta in phi angle = rotation about the right vector (pitch)
    const auto rotationPitch =
        glm::rotate(glm::mat4(1.f), -dPhi, this->getRightVector());

    // adjust by lookat point, do rotations about unit vectors, adjust back
    this->_position -= this->_lookAtPoint;
    this->_position =
        rotationYaw * rotationPitch * glm::vec4(this->_position, 1.f);
    this->_position += this->_lookAtPoint;

    recomputeOrientation();
}

void ArcballCam::zoom(const float zoomFactor) {
    this->_radius += zoomFactor; // update radius
    this->_radius = glm::clamp(this->_radius, MIN_ZOOM, MAX_ZOOM);

    // auto radius = glm::length(this->_position - this->_lookAtPoint);
    // radius += glm::clamp(zoomFactor, MIN_ZOOM, MAX_ZOOM);

    // _clampRadius(); // bounds check radius
    recomputeOrientation();
}

glm::mat4 ArcballCam::getViewMatrix() const { return _viewMatrix; }

glm::vec3 ArcballCam::getPosition() const { return _position; }

glm::vec3 ArcballCam::getViewDirection() const {
    // camera forward is -z
    return -glm::normalize(glm::transpose(this->_viewMatrix)[2]);
}

glm::vec3 ArcballCam::getRightVector() const {
    // x column
    return glm::normalize(glm::transpose(this->_viewMatrix)[0]);
}

glm::vec3 ArcballCam::getUpVector() const {
    return glm::normalize(this->_upVector);
}

void ArcballCam::setLookAtPoint(const glm::vec3& lookAtPoint) {
    _lookAtPoint = lookAtPoint;

    recomputeOrientation();
}

void ArcballCam::setUpVector(const glm::vec3& upVector) {
    _upVector = upVector;

    recomputeOrientation();
}

// *****************************************************************************
// Private

void ArcballCam::recomputeOrientation() {
    // _position = glm::vec3(_radius * glm::sin(_theta) * glm::sin(_phi),
    //                       -_radius * glm::cos(_phi),
    //                       -_radius * glm::cos(_theta) * glm::sin(_phi)) +
    //             _lookAtPoint;

    // this->_position = {
    //     this->_radius * glm::sin(this->_phi) * glm::cos(this->_theta),
    //     this->_radius * glm::sin(this->_phi) * glm::sin(this->_theta),
    //     this->_radius * glm::cos(this->_phi),
    // };

    this->_viewMatrix =
        glm::lookAt(this->_position, this->_lookAtPoint, this->getUpVector());
}

}; // namespace vxn
