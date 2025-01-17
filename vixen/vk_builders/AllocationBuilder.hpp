#pragma once

#include "../vk_types.hpp"

namespace vxn::vkutils {

class AllocationBuilder {
  public:
    VmaAllocationCreateInfo build() const;

    /* Allocation Create Info ----------------------------------------------- */

    AllocationBuilder& flags(const VmaAllocationCreateFlags flags);
    AllocationBuilder& flag(const VmaAllocationCreateFlagBits flag_bit);

    AllocationBuilder& usage(const VmaMemoryUsage usage);

    AllocationBuilder& requiredFlags(const VkMemoryPropertyFlags requiredFlags);
    AllocationBuilder&
    requiredFlag(const VkMemoryPropertyFlagBits requiredFlag_bit);
    AllocationBuilder&
    preferredFlags(const VkMemoryPropertyFlags preferredFlags);
    AllocationBuilder&
    preferredFlag(const VkMemoryPropertyFlagBits preferredFlag_bit);
    AllocationBuilder& memoryTypeBits(const uint32_t memoryTypeBits);
    AllocationBuilder& memoryTypeBit(const uint32_t memoryTypeBit);

    AllocationBuilder& pool(const VmaPool pool);
    AllocationBuilder& pUserData(void* const pUserData);
    AllocationBuilder& priority(const float priority);

  protected:
    /**
     * Default values for memory allocation. All values can be left at default
     * if the user knows what they're doing.
     */
    VmaAllocationCreateInfo _allocInfo = {
        .flags = 0,

        // good for many use cases, but needs some special flags to allow
        // mapping (see VMA documentation)
        .usage = VMA_MEMORY_USAGE_AUTO,

        // these three are Vulkan enums
        .requiredFlags = 0,
        .preferredFlags = 0,
        .memoryTypeBits = 0,

        .pool = VK_NULL_HANDLE,
        .pUserData = nullptr,
        .priority = 0.f,
    };
}; // class vxn::vkutils::AllocationBuilder

} // namespace vxn::vkutils
