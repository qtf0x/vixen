#pragma once

#include "vk_types.hpp"

#include <span>

namespace vxn::vkutils {

/* -- Command Pools and Buffers -- */

VkCommandPoolCreateInfo
command_pool_create_info(const uint32_t queueFamilyIndex,
                         VkCommandPoolCreateFlags flags = 0);

VkCommandBufferAllocateInfo
command_buffer_allocate_info(const VkCommandPool commandPool,
                             const uint32_t commandBufferCount = 1);

VkCommandBufferBeginInfo
command_buffer_begin_info(const VkCommandBufferUsageFlags flags = 0);

VkCommandBufferSubmitInfo
command_buffer_submit_info(const VkCommandBuffer commandBuffer);

/* -- Synchronization Objects -- */

VkSemaphoreCreateInfo
semaphore_create_info(const VkSemaphoreCreateFlags flags = 0);

VkSemaphoreSubmitInfo
semaphore_submit_info(const VkSemaphore semaphore,
                      const VkPipelineStageFlags2 stageMask);

VkFenceCreateInfo fence_create_info(const VkFenceCreateFlags flags = 0);

VkSubmitInfo2
submit_info(const std::span<const VkSemaphoreSubmitInfo> waitSemaphoreInfos,
            const std::span<const VkCommandBufferSubmitInfo> commandBufferInfos,
            const std::span<const VkSemaphoreSubmitInfo> signalSemaphoreInfos);

/* -- Buffers and Memory -- */

struct AllocationCreateInfo {
  public:
    VmaAllocationCreateInfo get() const;
    AllocationCreateInfo& flags(const VmaAllocationCreateFlags flags);
    AllocationCreateInfo& usage(const VmaMemoryUsage usage);
    AllocationCreateInfo& requiredFlags(const VkMemoryPropertyFlags flags);

  private:
    VmaAllocationCreateInfo _allocInfo = {
        .usage = VMA_MEMORY_USAGE_AUTO,
        .pool = VK_NULL_HANDLE,
    };
};

} // namespace vxn::vkutils
