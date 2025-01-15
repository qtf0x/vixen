#include "ArcballCam.hpp"

#include <glm/common.hpp>               // for clamp
#include <glm/gtc/matrix_transform.hpp> // for lookat
#include <glm/trigonometric.hpp>        // for sin, cos, etc.

// *****************************************************************************
// Public

namespace vxn {

void ArcballCam::rotate(const float dTheta, const float dPhi) {
    _theta += dTheta; // update theta
    _phi += dPhi;     // update phi

    _clampPhi();            // bounds check phi
    recomputeOrientation(); // convert to cartesian
}

void ArcballCam::zoom(const float zoomFactor) {
    _radius += zoomFactor; // update radius

    _clampRadius();         // bounds check radius
    recomputeOrientation(); // convert to cartesian
}

glm::mat4 ArcballCam::getViewMatrix() const { return _viewMatrix; }

glm::vec3 ArcballCam::getPosition() const { return _position; }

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

void ArcballCam::_clampPhi() {
    _phi = glm::clamp(_phi, 0.001f, glm::pi<float>() - 0.001f);
}

void ArcballCam::_clampRadius() {
    _radius = glm::clamp(_radius, MIN_ZOOM, MAX_ZOOM);
}

void ArcballCam::recomputeOrientation() {
    _position = glm::vec3(_radius * glm::sin(_theta) * glm::sin(_phi),
                          -_radius * glm::cos(_phi),
                          -_radius * glm::cos(_theta) * glm::sin(_phi)) +
                _lookAtPoint;

    _viewMatrix = glm::lookAt(_position, _lookAtPoint, _upVector);
}

}; // namespace vxn
