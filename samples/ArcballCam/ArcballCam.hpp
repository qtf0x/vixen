#pragma once

#define GLM_FORCE_RADIANS
#define GLM_FORCE_DEFAULT_ALIGNED_GENTYPES
#define GLM_FORCE_DEPTH_ZERO_TO_ONE
#include <glm/gtc/constants.hpp> // for pi
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

namespace vxn {

class ArcballCam {
  public:
    ArcballCam() = default;
    ArcballCam(const glm::vec3 initPos, const glm::vec3 initLookAt,
               const glm::vec3 initUpVec);
    ArcballCam(const float theta, const float phi, const float radius)
        : _theta(theta), _phi(phi), _radius(radius) {};

    void init(const glm::vec3 initPos, const glm::vec3 initLookAt,
              const glm::vec3 initUpVec);

    /**
     * @brief rotates the camera's POV by adding to theta & phi then ensuring
     * phi stays within [0, pi] range and finally calls through to
     * recomputeOrientation() to update the view parameters after the rotation
     *
     * @param dTheta change in rotation of theta represented in radians
     * @param dPhi change in rotation of phi represented in radians
     */
    void rotate(const float dTheta, const float dPhi);

    /**
     * @brief adjust the distance of the camera from the lookat point
     *
     * @param zoomFactor amount to change camera radius by (positive or
     * negative)
     */
    void zoom(const float zoomFactor);

    // *************************************************************************
    // Getters + Setters

    glm::mat4 getViewMatrix() const;

    glm::vec3 getPosition() const;

    glm::vec3 getViewDirection() const;

    glm::vec3 getRightVector() const;

    glm::vec3 getUpVector() const;

    void setLookAtPoint(const glm::vec3& lookAtPoint);

    void setUpVector(const glm::vec3& upVector);

  private:
    // TODO: make min/max dynamic, engine can set them as necessary
    // sphere is radius 1, so keep us outside of it
    static constexpr float MIN_ZOOM{0.01f}, MAX_ZOOM{1000.f};

    float _theta;  // spherical angle for yaw direction in radians
    float _phi;    // spherical angle for pitch direction in radians
    float _radius; // spherical magnitude for direction in world space

    // cartesian position in world space of the camera
    glm::vec3 _position = {0.f, 0.f, -10.f};

    // world space point in front of the camera
    glm::vec3 _lookAtPoint = {0.f, 0.f, 0.f};

    // up vector of the camera specified in world space
    glm::vec3 _upVector = {0.f, 1.f, 0.f};

    // view matrix (inverse of camera matrix)
    glm::mat4 _viewMatrix = glm::mat4(1.f);

    /**
     * @brief uses theta, phi, & radius to update camera's view matrix
     * parameters (camera orientation controlled via spherical coordinates, this
     * method orients/positions cameria in cartesian coordinates)
     */
    void recomputeOrientation();
};

}; // namespace vxn
