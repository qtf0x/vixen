/**
 * @file ArcballCam.hpp
 * @author Vincent Marias <qtf0x@pm.me>
 * @brief Part of the VixEn rendering engine.
 *
 * @desc
 * @copyright (c) 2025 Vincent Marias. All rights reserved.
 */

#pragma once

#include "Camera.hpp"

#include "types.hpp"

namespace vxn {

class ArcballCam : public Camera {
  public:
    auto registerCallbacks(GLFWwindow* window) -> void override;

    auto handleKeyEvent(GLFWwindow* window, int key, int scancode, int action,
                        int mods) -> void;

    auto cursorMove(f32 xpos, f32 ypos, u32 viewportWidth, u32 viewportHeight,
                    bool dragged) -> void;

    auto handleMouseButtonEvent(GLFWwindow* window, int button, int action,
                                int mods) -> void;

    auto update() -> void;

    /* Getters -------------------------------------------------------------- */

    [[nodiscard]] auto getRotationMtx() const -> glm::mat4;

    auto getViewTransform() -> glm::mat4 override;
    auto getRightVector() const -> glm::vec3;

  private:
    glm::vec3 _velocity = {0.f, 0.f, 0.f};
    float _pitch = 0.f; // vertical rotation in radians
    float _yaw = 0.f;   // horizontal rotation in radians

    double _cursorX = 0.0, _cursorY = 0.0;
    int _mouseLeftButtonState = 0;
    glm::vec3 _center = {0.f, 0.f, 0.f};
};

} // namespace vxn
