#include "Camera.hpp"

#include <glm/gtc/matrix_transform.hpp> // for lookAt

/* -- Public -- */

glm::vec3 vxn::Camera::getPosition() const { return this->_position; };
glm::vec3 vxn::Camera::getLookAtPoint() const { return this->_lookAtPoint; };
glm::vec3 vxn::Camera::getUpVector() const { return this->_upVector; };
float vxn::Camera::getVFOV() const { return this->_vFOV; };
float vxn::Camera::getAspectRatio() const { return this->_aspectRatio; };
float vxn::Camera::getNearPlane() const { return this->_nearPlane; };
float vxn::Camera::getFarPlane() const { return this->_farPlane; };
glm::mat4 vxn::Camera::getViewMtx() const { return this->_viewMtx; };
glm::mat4 vxn::Camera::getProjMtx() const { return this->_projMtx; };

/* -- Protected -- */

void vxn::Camera::_recomputeViewMtx() {
    this->_viewMtx =
        glm::lookAt(this->_position, this->_lookAtPoint, this->_upVector);
}

void vxn::Camera::_recomputeOrientation() {
    this->_recomputeViewMtx();
    this->_recomputeProjMtx();
}
