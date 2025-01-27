/**
 * @file DescriptorAllocatorGrowable.hpp
 * @author Vincent Marias <qtf0x@pm.me>
 * @brief Part of VixEn.
 *
 * @desc Handles a number of a descriptor pools. Grows as necessary to
 * accommodate descriptor set allocation requests.
 * @copyright (c) 2025 Vincent Marias. All rights reserved.
 */

#pragma once

#include "vk_builders/ObjectManager.hpp"
#include "vk_types.hpp"

#include <memory> // for shared_ptr
#include <span>

namespace vxn::vkutils {

class DescriptorAllocatorGrowable {
  public:
    static constexpr uint32_t MAX_SETS_PER_POOL = 4096u;

    struct PoolSizeRatio {
        VkDescriptorType type {};
        float ratio = 0.f;
    };

    void init(const VkDevice device, const uint32_t initialSets,
              const std::span<const PoolSizeRatio> poolRatios,
              const std::shared_ptr<ObjectManager>& manager = nullptr,
              const VkDescriptorPoolCreateFlags poolFlags = 0);

    /**
     * @brief Resets all pools managed by this object, invalidating all
     * descriptor sets allocated from them.
     */
    void reset_pools();

    /**
     * @brief Attempt to allocate a descriptor set using the given layout.
     */
    VkDescriptorSet allocate(const VkDescriptorSetLayout layout,
                             void* pNext = nullptr);

  private:
    bool _isInitialized = false;

    /** Logical device to use for creation/deletion of object */
    VkDevice _device = VK_NULL_HANDLE;
    std::shared_ptr<ObjectManager> _manager = nullptr;

    /**
     * @brief Retrieve a pool from _readyPools, or create a new one.
     * @return A descriptor pool to try allocating from.
     */
    VkDescriptorPool _get_pool();

    VkDescriptorPool _create_pool(const uint32_t setCount,
                                  std::span<const PoolSizeRatio> poolRatios);

    std::vector<PoolSizeRatio> _ratios;
    std::vector<VkDescriptorPool> _fullPools;  // can't be used for allocations
    std::vector<VkDescriptorPool> _readyPools; // likely can allocate more
    uint32_t _setsPerPool = 0;
    VkDescriptorPoolCreateFlags _createFlags = 0;
};

} // namespace vxn::vkutils
