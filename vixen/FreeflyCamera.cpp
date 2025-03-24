/**
 * @file FreeflyCamera.cpp
 * @author Vincent Marias <qtf0x@pm.me>
 * @brief Part of the VixEn rendering engine.
 *
 * @desc
 * @copyright (c) 2025 Vincent Marias. All rights reserved.
 */

#include "FreeflyCamera.hpp"

#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/quaternion.hpp>

namespace vxn {

auto FreeflyCamera::registerCallbacks(GLFWwindow* const window) -> void {
    // TODO
}

auto FreeflyCamera::handleKeyEvent(GLFWwindow* const window, const int key,
                                   const int scancode, const int action,
                                   const int mods) -> void {
    float actionModifier = 0.f;
    if (action == GLFW_PRESS || action == GLFW_REPEAT) {
        actionModifier = 1.f;
    } else if (action == GLFW_RELEASE) {
        actionModifier = 0.f;
    } else {
        return;
    }

    if (mods == GLFW_MOD_SHIFT) {
        actionModifier *= 100.f;
    }

    // TODO: Fix key coupling (hold A and D, release one, stops).
    switch (key) {
    case GLFW_KEY_W:
        this->_velocity.z = -1.f * actionModifier;
        break;
    case GLFW_KEY_A:
        this->_velocity.x = -1.f * actionModifier;
        break;
    case GLFW_KEY_S:
        this->_velocity.z = 1.f * actionModifier;
        break;
    case GLFW_KEY_D:
        this->_velocity.x = 1.f * actionModifier;
        break;
    default:
        break;
    }
}

auto FreeflyCamera::handleMouseMoveEvent(GLFWwindow* const window,
                                         const double xpos, const double ypos)
    -> void {
    if (this->_mouseLeftButtonState == GLFW_PRESS) {
        int viewPortWidth = 0, viewPortHeight = 0;
        glfwGetFramebufferSize(window, &viewPortWidth, &viewPortHeight);

        // theta can do full rotation, phi can do half
        const float thetaStep =
            glm::tau<float>() / static_cast<float>(viewPortWidth);
        const float phiStep =
            glm::pi<float>() / static_cast<float>(viewPortHeight);

        // how much did the user move the mouse?
        const float dTheta =
            static_cast<float>(xpos - this->_cursorX) * thetaStep;
        const float dPhi = static_cast<float>(ypos - this->_cursorY) * phiStep;

        this->_yaw += dTheta;
        this->_pitch -= dPhi;
    }

    this->_cursorX = xpos;
    this->_cursorY = ypos;
}

auto FreeflyCamera::handleMouseButtonEvent(GLFWwindow* const window,
                                           const int button, const int action,
                                           const int mods) -> void {
    if (button == GLFW_MOUSE_BUTTON_LEFT) {
        this->_mouseLeftButtonState = action;
    }
}

auto FreeflyCamera::update() -> void {
    // TODO: Pass in delta time between frames, use it to scale velocity to
    // account for fluctuations in engine speed.
    this->setPosition(this->_pos +
                      glm::vec3(this->getRotationMtx() *
                                glm::vec4(this->_velocity * 0.01f, 0.f)));
}

auto FreeflyCamera::getRotationMtx() const -> glm::mat4 {
    const auto pitchRot =
        glm::angleAxis(this->_pitch, glm::vec3(1.f, 0.f, 0.f));
    const auto yawRot = glm::angleAxis(this->_yaw, glm::vec3(0.f, -1.f, 0.f));

    return glm::toMat4(yawRot) * glm::toMat4(pitchRot);
}

glm::mat4 FreeflyCamera::getViewTransform() {
    // move the world in the opposite direction of the camera
    const glm::mat4 camTranslation = glm::translate(glm::mat4(1.f), this->_pos);
    const glm::mat4 camRotation = this->getRotationMtx();

    return glm::inverse(camTranslation * camRotation);
}

} // namespace vxn
