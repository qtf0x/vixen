/**
 * @file vixen.hpp
 * @author Vincent Marias <qtf0x@pm.me>
 * @brief Part of the ViXEn render system.
 *
 * @desc Engine main public interface.
 * @copyright (c) 2025 Vincent Marias. All rights reserved.
 */

#pragma once

#define VK_USE_PLATFORM_WAYLAND_KHR
#define GLFW_INCLUDE_NONE
#define GLFW_INCLUDE_VULKAN // GLFW will include vulkan.h itself
#include <GLFW/glfw3.h>

namespace vxn {

bool has_stencil_component(VkFormat fmt);

} // namespace vxn
