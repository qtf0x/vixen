#pragma once

#include "Camera.hpp"

namespace vxn {

class ArcballCamera : public Camera {
  public:
    auto registerCallbacks(GLFWwindow* window) -> void override;

    /**
     * @brief Rotates the camera's POV by adding to theta (yaw) & phi (pitch).
     *
     * @param dYaw change in rotation of theta; specified in radians
     * @param dPitch change in rotation of phi; specified in radians
     */
    auto rotate(float dYaw, float dPitch) -> void;

    /**
     * @brief Adjust the distance of the camera from the center point.
     *
     * @param zoomFactor amount to change camera radius by (positive or
     * negative)
     */
    auto zoom(float zoomFactor) -> void;

    // do not let the user set basic orientation directly
    auto initOrientation(glm::vec3 position, glm::vec3 lookAtPnt,
                         glm::vec3 upVector) -> void override {};

    auto initOrientation(glm::vec3 center, float radius = 1.f, float yaw = 0.f,
                         float pitch = 0.f) -> void;

    /* Getters -------------------------------------------------------------- */

    [[nodiscard]] auto getRightVector() const -> glm::vec3;

    /* Setters -------------------------------------------------------------- */

    auto setCenter(glm::vec3 center) -> void;
    auto setRadius(float radius) -> void;
    auto setYaw(float yaw) -> void;
    auto setPitch(float pitch) -> void;

  private:
    glm::vec3 _center = glm::vec3(0.f);
    float _radius = 1.f; // distance from center of sphere
    float _theta = 0.f;  // spherical angle for yaw direction in radians
    float _phi = 0.f;    // spherical angle for pitch direction in radians
};

}; // namespace vxn
