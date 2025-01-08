#pragma once

#include "vk_types.hpp"

namespace vxn::vkutils {

bool has_stencil_component(const VkFormat format);

void transition_image_layout(const VkCommandBuffer commandBuffer,
                             const VkImage image, const VkFormat format,
                             const VkImageLayout oldLayout,
                             const VkImageLayout newLayout,
                             const uint32_t mipLevels = 1);

} // namespace vxn::vkutils
