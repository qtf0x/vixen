/**
 * @file Camera.hpp
 * @author Vincent Marias <qtf0x@pm.me>
 * @date 01/03/2025
 *
 * @brief Part of the VixEn rendering engine.
 * @desc Abstract camera class for creating world-space camera objects.
 */
#pragma once

#define GLM_FORCE_RADIANS
#define GLM_FORCE_DEFAULT_ALIGNED_GENTYPES
#define GLM_FORCE_DEPTH_ZERO_TO_ONE
#include <glm/glm.hpp>

namespace vxn {

class Camera {
  public:
    Camera(const glm::vec3& position, const glm::vec3& lookAtPoint,
           const glm::vec3& upVector, const float vFOV, const float aspectRatio,
           const float nearPlane, const float farPlane)
        : _position(position), _lookAtPoint(lookAtPoint),
          _upVector(glm::normalize(upVector)), _vFOV(vFOV),
          _aspectRatio(aspectRatio), _nearPlane(nearPlane),
          _farPlane(farPlane) {};
    virtual ~Camera() = default;

    glm::vec3 getPosition() const;
    glm::vec3 getLookAtPoint() const;
    glm::vec3 getUpVector() const;
    float getVFOV() const;
    float getAspectRatio() const;
    float getNearPlane() const;
    float getFarPlane() const;
    glm::mat4 getViewMtx() const;
    glm::mat4 getProjMtx() const;

  protected:
    virtual void _recomputeViewMtx();
    virtual void _recomputeProjMtx() = 0;

    void _recomputeOrientation();

    /** Cartesian coordinates of camera in world space. */
    glm::vec3 _position;

    /** Cartesian coordinates of point in front of camera, in world space. */
    glm::vec3 _lookAtPoint;

    /** Cartesian vector specifying "up" direction for camera, in world space.
     */
    glm::vec3 _upVector;

    float _vFOV;

    float _aspectRatio;

    float _nearPlane, _farPlane;

    /** Full camera view matrix (inverse of camera matrix). Takes coordinates
     * from world space to eye space. */
    glm::mat4 _viewMtx;

    /** Full projection matrix. Takes coordinates from eye space to clip space.
     */
    glm::mat4 _projMtx;
};

}; // namespace vxn
