#pragma once

#include "vk_types.hpp"

#include <functional> // for function
#include <memory>     // for shared_ptr
#include <span>
#include <stack>

namespace vxn::vkutils {

class DescriptorAllocator {
  public:
    struct PoolSizeRatio {
        VkDescriptorType type;
        float ratio;
    };

    /**
     * Creates a pool capable of allocating descriptors based on the provided
     * ratios. For example, you could request that 30% of the available
     * descriptors be image samplers and the other 70% be uniform buffers.
     */
    void init_pool(
        const VkDevice device, const uint32_t maxSets,
        const std::span<const PoolSizeRatio> poolRatios,
        std::shared_ptr<std::stack<std::function<void()>>> deletors = nullptr,
        const VkDescriptorPoolCreateFlags poolFlags = 0);

    /**
     * Resets the entire descriptor pool, destroying all descriptor sets
     * allocated from it.
     */
    void reset_pool();

    /**
     * Attempt to allocate a descriptor set using the given layout.
     */
    VkDescriptorSet allocate(const VkDescriptorSetLayout layout);

  private:
    /** Logical device to use for creation/deletion of object */
    VkDevice _device = VK_NULL_HANDLE;

    VkDescriptorPool _pool = VK_NULL_HANDLE;

    std::shared_ptr<std::stack<std::function<void()>>> _deletors;
};

} // namespace vxn::vkutils
