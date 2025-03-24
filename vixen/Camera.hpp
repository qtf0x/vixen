/**
 * @file Camera.hpp
 * @author Vincent Marias <qtf0x@pm.me>
 *
 * @brief Part of the VixEn rendering engine.
 * @desc Abstract class for creating world-space camera objects. These handle
 * calculating and caching both the view (world->view space) and projection
 * (view->clip space) transformations.
 */

#pragma once

#include <cstdint> // for uint8_t

#define GLM_FORCE_RADIANS
#include <glm/gtc/constants.hpp> // for half_pi
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

#include <GLFW/glfw3.h>

namespace vxn {

class Camera {
  public:
    Camera() = default;
    virtual ~Camera() = default;

    /** Controls the type of projection transformation that is performed by the
     * camera. In particular, this determines the shape of the view frustum
     * before it gets transformed to clip space. */
    enum class ProjectionType : uint8_t { PERSPECTIVE, ORTHOGRAPHIC };

    /**
     * @brief Register GLFW callbacks for handling user input on the specified
     * window. Each camera can be registered to multiple windows. Derived
     * classes must handle all input.
     *
     * @param[out] window GLFW window to register callbacks to
     */
    virtual auto registerCallbacks(GLFWwindow* window) -> void = 0;

    /* Setters -------------------------------------------------------------- */

    virtual auto initOrientation(glm::vec3 position, glm::vec3 lookAtPnt,
                                 glm::vec3 upVector) -> void;

    virtual auto initFrustum(ProjectionType type, float vFOV, float nearPlane,
                             float farPlane) -> void;

    virtual auto initFrustum(ProjectionType type, float nearPlane,
                             float farPlane) -> void;

    auto setPosition(glm::vec3 position) -> void;
    auto setLookAtPoint(glm::vec3 lookAtPnt) -> void;
    auto setUpVector(glm::vec3 upVector) -> void;

    auto setProjectionType(ProjectionType type) -> void;
    auto setVFOV(float vFOV) -> void;
    auto setFramebufferDimensions(uint32_t width, uint32_t height) -> void;
    auto setNearPlane(float nearPlane) -> void;
    auto setFarPlane(float farPlane) -> void;

    /* Getters -------------------------------------------------------------- */

    [[nodiscard]] auto getPosition() const -> glm::vec3;
    [[nodiscard]] auto getLookAtPoint() const -> glm::vec3;
    [[nodiscard]] auto getUpVector() const -> glm::vec3;

    [[nodiscard]] auto getProjectionType() const -> ProjectionType;
    [[nodiscard]] auto getVFOV() const -> float;
    [[nodiscard]] auto getNearPlane() const -> float;
    [[nodiscard]] auto getFarPlane() const -> float;

    virtual auto getViewTransform() -> glm::mat4;

    /**
     * @brief Returns the correct projection transformation for this camera in
     * the framebuffer owned by the provided window.
     *
     * @param window[in] GLFW window to get framebuffer data from
     */
    // virtual auto getProjTransform(GLFWwindow* window) -> glm::mat4;

    /**
     * @brief Returns the correct projection transformation for the configured
     * framebuffer.
     */
    virtual auto getProjTransform(uint32_t framebufferWidth,
                                  uint32_t framebufferHeight) -> glm::mat4;

  protected:
    /* Orientation Parameters ----------------------------------------------- */

    /** Has the camera orientation changed since last time the view transform
     * was computed? */
    bool _orientationModified = true; // might use defaults in first calculation

    /** Camera body position; specified in world space. */
    glm::vec3 _pos = glm::vec3(0.f); // the origin

    /** Normalized point in front of camera; specified in world space. */
    glm::vec3 _lookAtPnt = {0.f, 0.f, -1.f}; // negative z-axis

    /** Controls camera roll; specified in world space; normalized. */
    glm::vec3 _upVec = {0.f, 1.f, 0.f}; // y-axis

    /* View Frustum Parameters ---------------------------------------------- */

    /** Has the view frustum changed since last time the projection transform
     * was computed? */
    bool _frustumModified = true; // might use defaults in first calculation

    ProjectionType _projectionType = ProjectionType::PERSPECTIVE;

    /** Vertical field of view; specified in radians. */
    float _vFOV = glm::half_pi<float>(); // 90 degrees

    /** Dimensions of the framebuffer, used to calculate aspect ratio or
     * orthographic view frustum. */
    uint32_t _framebufferWidth = 1280;
    uint32_t _framebufferHeight = 720;

    /** Near and far frustum clipping planes; swapped for better precision at
     * distance. */
    float _nearPlane = 1E4f;
    float _farPlane = 1E-1f;

    /* Transforms ----------------------------------------------------------- */

    /** Takes coordinates from world space to view space (inverse of camera
     * matrix). */
    glm::mat4 _viewTransform = glm::mat4(1.f);

    /** Takes coordinates from view space to clip space. */
    glm::mat4 _projectionTransform = glm::mat4(1.f);
};

}; // namespace vxn
