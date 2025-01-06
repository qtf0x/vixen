#pragma once

#include "vk_types.hpp"

namespace vxn::vkutils {

VkCommandPoolCreateInfo
command_pool_create_info(const uint32_t queueFamilyIndex,
                         VkCommandPoolCreateFlags flags = 0);

VkCommandBufferAllocateInfo
command_buffer_allocate_info(const VkCommandPool commandPool,
                             const uint32_t commandBufferCount = 1);

VkCommandBufferBeginInfo
command_buffer_begin_info(const VkCommandBufferUsageFlags flags = 0);

VkSemaphoreCreateInfo
semaphore_create_info(const VkSemaphoreCreateFlags flags = 0);

VkFenceCreateInfo fence_create_info(const VkFenceCreateFlags flags = 0);

} // namespace vxn::vkutils
