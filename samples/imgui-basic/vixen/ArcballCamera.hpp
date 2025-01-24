#pragma once

#include "PerspectiveCamera.hpp"

namespace vxn {

class ArcballCamera : public vxn::PerspectiveCamera {
  public:
    ArcballCamera(const glm::vec3& center, const float zoom, const float yaw,
                  const float pitch, const float vFOV, const float aspectRatio,
                  const float nearPlane, const float farPlane,
                  const float minZoom = 2.f, const float maxZoom = 10.f)
        : _rho(this->_calcRho(zoom)), _theta(this->_calcTheta(yaw)),
          _phi(this->_calcPhi(pitch)), _minZoom(minZoom), _maxZoom(maxZoom),
          PerspectiveCamera(this->_recomputePosition(), center,
                            glm::vec3(0.f, 0.f, 1.f), vFOV, aspectRatio,
                            nearPlane, farPlane) {
        this->_recomputeOrientation();
    }

  private:
    float _minZoom, _maxZoom;
    float _rho, _theta, _phi;

    glm::vec3 _recomputePosition();

    float _calcRho(const float zoomFactor);
    static float _calcTheta(const float yaw);
    static float _calcPhi(const float pitch);
};

}; // namespace vxn
