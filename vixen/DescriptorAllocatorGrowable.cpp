/**
 * @file DescriptorAllocatorGrowable.cpp
 * @author Vincent Marias <qtf0x@pm.me>
 * @brief Part of VixEn.
 *
 * @desc
 * @copyright (c) 2025 Vincent Marias. All rights reserved.
 */

#include "DescriptorAllocatorGrowable.hpp"

#include <algorithm> // for min
#include <format>
#include <stdexcept> // for runtime_error

#include <cassert>

namespace vxn::vkutils {

/* Public ------------------------------------------------------------------- */

void DescriptorAllocatorGrowable::init(
    const VkDevice device, const uint32_t initialSets,
    const std::span<const PoolSizeRatio> poolRatios,
    const std::shared_ptr<ObjectManager>& manager /*= nullptr*/,
    const VkDescriptorPoolCreateFlags poolFlags /*= 0*/) {
    assert(device != VK_NULL_HANDLE);
    assert(!poolRatios.empty());

    this->_device = device;
    this->_setsPerPool = initialSets;

    // copy pool ratios for allocation later
    this->_ratios.clear();
    this->_ratios.insert(this->_ratios.end(), poolRatios.cbegin(),
                         poolRatios.cend());
    this->_ratios.shrink_to_fit();

    this->_manager = manager;
    this->_createFlags = poolFlags;

    // other methods can't be called before this one
    this->_isInitialized = true;
}

void DescriptorAllocatorGrowable::reset_pools() {
    for (const auto pool : this->_readyPools) {
        vkResetDescriptorPool(this->_device, pool, 0);
    }

    // move pools from full -> ready as we reset them
    for (const auto pool : this->_fullPools) {
        vkResetDescriptorPool(this->_device, pool, 0);
        this->_readyPools.push_back(pool);
    }
    this->_fullPools.clear();
}

VkDescriptorSet
DescriptorAllocatorGrowable::allocate(const VkDescriptorSetLayout layout,
                                      void* pNext /*= nullptr*/) {
    assert(this->_isInitialized);
    assert(layout != VK_NULL_HANDLE);

    auto pool = this->_get_pool();

    VkDescriptorSetAllocateInfo allocInfo = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
        .pNext = pNext,

        .descriptorPool = pool,
        .descriptorSetCount = 1,
        .pSetLayouts = &layout,
    };

    VkDescriptorSet ds = VK_NULL_HANDLE;

    if (const auto res =
            vkAllocateDescriptorSets(this->_device, &allocInfo, &ds);
        // need to try another pool
        res == VK_ERROR_OUT_OF_POOL_MEMORY || res == VK_ERROR_FRAGMENTED_POOL) {
        this->_fullPools.push_back(pool);

        pool = this->_get_pool();
        allocInfo.descriptorPool = pool;

        // shouldn't be more than one full pool in _readyPools
        VK_CHECK(vkAllocateDescriptorSets(this->_device, &allocInfo, &ds));
    }

    // this pool will be tried on next allocation
    this->_readyPools.push_back(pool);

    return ds;
}

/* Private ------------------------------------------------------------------ */

VkDescriptorPool DescriptorAllocatorGrowable::_get_pool() {
    VkDescriptorPool newPool = VK_NULL_HANDLE;

    if (!this->_readyPools.empty()) {
        // pull last ready pool
        newPool = this->_readyPools.back();
        this->_readyPools.pop_back();
    } else {
        // need to create a new pool
        newPool = this->_create_pool(this->_setsPerPool, this->_ratios);

        // exponential growth to slow pool creation
        this->_setsPerPool =
            std::min(this->_setsPerPool * 2U, MAX_SETS_PER_POOL);
    }

    return newPool;
}

VkDescriptorPool DescriptorAllocatorGrowable::_create_pool(
    const uint32_t setCount, const std::span<const PoolSizeRatio> poolRatios) {
    assert(this->_isInitialized);

    // get numbers/types of available descriptors
    std::vector<VkDescriptorPoolSize> poolSizes(poolRatios.size());
    std::ranges::transform(
        poolRatios, poolSizes.begin(),
        [setCount](const PoolSizeRatio& ratio) -> VkDescriptorPoolSize {
            return {
                .type = ratio.type,
                .descriptorCount =
                    static_cast<uint32_t>(ratio.ratio * setCount),
            };
        });

    // create the pool
    const VkDescriptorPoolCreateInfo poolInfo = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,

        .maxSets = setCount,
        .poolSizeCount = static_cast<uint32_t>(poolSizes.size()),
        .pPoolSizes = poolSizes.data(),
    };

    VkDescriptorPool newPool = VK_NULL_HANDLE;
    VK_CHECK(
        vkCreateDescriptorPool(this->_device, &poolInfo, nullptr, &newPool));

    // register the pool for deletion later
    if (this->_manager) {
        this->_manager->register_deletor([device = this->_device, newPool] {
            vkDestroyDescriptorPool(device, newPool, nullptr);
        });
    }

    return newPool;
}

} // namespace vxn::vkutils
