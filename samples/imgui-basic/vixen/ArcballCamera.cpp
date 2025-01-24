#include "ArcballCamera.hpp"

#include <glm/gtc/constants.hpp> // for pi, tau

/* -- Private -- */

glm::vec3 vxn::ArcballCamera::_recomputePosition() {
    this->_position =
        this->_lookAtPoint +
        glm::vec3(this->_rho * glm::sin(this->_theta) * glm::sin(this->_phi),
                  -this->_rho * glm::cos(this->_phi),
                  -this->_rho * glm::cos(this->_theta) * glm::sin(this->_phi));

    //this->_recomputeOrientation();

    return this->_position;
}

float vxn::ArcballCamera::_calcRho(const float zoomFactor) {
    return this->_minZoom + zoomFactor * (this->_maxZoom - this->_minZoom);
}

float vxn::ArcballCamera::_calcTheta(const float yaw) {
    return glm::tau<float>() * yaw;
}

float vxn::ArcballCamera::_calcPhi(const float pitch) {
    return glm::pi<float>() * pitch;
}
