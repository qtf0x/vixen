#include "vk_initializers.hpp"

namespace vxn::vkutils {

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

VkSemaphoreCreateInfo
semaphore_create_info(const VkSemaphoreCreateFlags flags /*= 0*/) {
    return {
        .sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO,
        .pNext = VK_NULL_HANDLE,

        .flags = flags,
    };
}

VkFenceCreateInfo fence_create_info(const VkFenceCreateFlags flags /*= 0*/) {
    return {
        .sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO,
        .pNext = VK_NULL_HANDLE,

        .flags = flags,
    };
}

} // namespace vxn::vkutils
