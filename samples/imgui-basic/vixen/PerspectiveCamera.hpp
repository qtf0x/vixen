#pragma once

#include "Camera.hpp"

namespace vxn {

class PerspectiveCamera : public vxn::Camera {
  public:
    PerspectiveCamera(const glm::vec3& position, const glm::vec3& lookAtPoint,
                      const glm::vec3& upVector, const float vFOV,
                      const float aspectRatio, const float nearPlane,
                      const float farPlane)
        : Camera(position, lookAtPoint, upVector, vFOV, aspectRatio, nearPlane,
                 farPlane) {
        this->_recomputeOrientation();
    }
    virtual ~PerspectiveCamera() = default;

  protected:
    virtual void _recomputeProjMtx() final;
};

}; // namespace vxn
