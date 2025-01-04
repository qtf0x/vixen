#include "PerspectiveCamera.hpp"

#include <glm/gtc/matrix_transform.hpp> // for perspective

/* -- Protected -- */

void vxn::PerspectiveCamera::_recomputeProjMtx() {
    this->_projMtx = glm::perspective(this->_vFOV, this->_aspectRatio,
                                      this->_nearPlane, this->_farPlane);
}
