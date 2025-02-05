#include "vk_initializers.hpp"

namespace vxn::vkutils {

/* -- Command Pools and Buffers -- */

VkCommandPoolCreateInfo
command_pool_create_info(const uint32_t queueFamilyIndex,
                         VkCommandPoolCreateFlags flags /*= 0*/) {
    return {
        .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
        .pNext = VK_NULL_HANDLE,

        .flags = flags,
        .queueFamilyIndex = queueFamilyIndex,
    };
}

VkCommandBufferAllocateInfo
command_buffer_allocate_info(const VkCommandPool commandPool,
                             const uint32_t commandBufferCount /*= 1*/) {
    return {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
        .pNext = VK_NULL_HANDLE,

        .commandPool = commandPool,
        .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
        .commandBufferCount = commandBufferCount,
    };
}

VkCommandBufferBeginInfo
command_buffer_begin_info(const VkCommandBufferUsageFlags flags /*= 0*/) {
    return {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
        .pNext = VK_NULL_HANDLE,

        .flags = flags,
        .pInheritanceInfo = VK_NULL_HANDLE,
    };
}

VkCommandBufferSubmitInfo
command_buffer_submit_info(const VkCommandBuffer commandBuffer) {
    return {
        .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO,
        .pNext = VK_NULL_HANDLE,

        .commandBuffer = commandBuffer,
        .deviceMask = 0,
    };
}

/* -- Synchronization Objects -- */

VkSemaphoreCreateInfo
semaphore_create_info(const VkSemaphoreCreateFlags flags /*= 0*/) {
    return {
        .sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO,
        .pNext = VK_NULL_HANDLE,

        .flags = flags,
    };
}

VkSemaphoreSubmitInfo
semaphore_submit_info(const VkSemaphore semaphore,
                      const VkPipelineStageFlags2 stageMask) {
    return {
        .sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO,
        .pNext = VK_NULL_HANDLE,

        .semaphore = semaphore,
        .value = 1, // for timeline semaphores
        .stageMask = stageMask,
        .deviceIndex = 0, // for multi-gpu semaphores
    };
}

VkFenceCreateInfo fence_create_info(const VkFenceCreateFlags flags /*= 0*/) {
    return {
        .sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO,
        .pNext = VK_NULL_HANDLE,

        .flags = flags,
    };
}

VkSubmitInfo2
submit_info(const std::span<const VkSemaphoreSubmitInfo> waitSemaphoreInfos,
            const std::span<const VkCommandBufferSubmitInfo> commandBufferInfos,
            const std::span<const VkSemaphoreSubmitInfo> signalSemaphoreInfos) {
    return {
        .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2,
        .pNext = VK_NULL_HANDLE,
        .flags = 0,

        .waitSemaphoreInfoCount =
            static_cast<uint32_t>(waitSemaphoreInfos.size()),
        .pWaitSemaphoreInfos = waitSemaphoreInfos.data(),

        .commandBufferInfoCount =
            static_cast<uint32_t>(commandBufferInfos.size()),
        .pCommandBufferInfos = commandBufferInfos.data(),

        .signalSemaphoreInfoCount =
            static_cast<uint32_t>(signalSemaphoreInfos.size()),
        .pSignalSemaphoreInfos = signalSemaphoreInfos.data(),
    };
}

/* -- Buffers and Memory -- */

VmaAllocationCreateInfo AllocationCreateInfo::get() const {
    return this->_allocInfo;
}

AllocationCreateInfo&
AllocationCreateInfo::flags(const VmaAllocationCreateFlags flags) {
    this->_allocInfo.flags = flags;
    return *this;
}

AllocationCreateInfo& AllocationCreateInfo::usage(const VmaMemoryUsage usage) {
    this->_allocInfo.usage = usage;
    return *this;
}

AllocationCreateInfo&
AllocationCreateInfo::requiredFlags(const VkMemoryPropertyFlags flags) {
    this->_allocInfo.requiredFlags = flags;
    return *this;
}

} // namespace vxn::vkutils
