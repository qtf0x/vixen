#pragma once

#include <array>
#include <deque>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include <cstdint> // for uint32_t

#define VK_USE_PLATFORM_WAYLAND_KHR
#define GLFW_INCLUDE_VULKAN // GLFW will include vulkan.h itself
#include <GLFW/glfw3.h>
// #define GLFW_EXPOSE_NATIVE_WAYLAND
// #include <GLFW/glfw3native.h>

#include <vk_mem_alloc.h>
#include <vulkan/vk_enum_string_helper.h>

#include <fmt/core.h>

#define GLM_FORCE_RADIANS
#define GLM_FORCE_DEFAULT_ALIGNED_GENTYPES
#define GLM_FORCE_DEPTH_ZERO_TO_ONE
#include <glm/mat4x4.hpp>
#include <glm/vec4.hpp>

#define VK_CHECK(x)                                                            \
    do {                                                                       \
        VkResult err = x;                                                      \
        if (err) {                                                             \
            fmt::print("Detected Vulkan error: {}", string_VkResult(err));     \
            abort();                                                           \
        }                                                                      \
    } while (0)                                                                \
