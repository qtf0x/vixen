#include "DescriptorAllocator.hpp"

#include <format>
#include <stdexcept> // for runtime_error

namespace vxn::vkutils {

void DescriptorAllocator::init_pool(
    const VkDevice device, const uint32_t maxSets,
    const std::span<const PoolSizeRatio> poolRatios,
    const std::shared_ptr<ObjectManager> manager /*= nullptr*/,
    const VkDescriptorPoolCreateFlags poolFlags /*= 0*/) {
    // get numbers/types of available descriptors
    std::vector<VkDescriptorPoolSize> poolSizes;
    poolSizes.reserve(poolRatios.size());
    for (const auto ratio : poolRatios) {
        poolSizes.push_back({
            .type = ratio.type,
            .descriptorCount = static_cast<uint32_t>(ratio.ratio * maxSets),
        });
    }

    // create the pool
    VkDescriptorPoolCreateInfo poolInfo{};
    poolInfo = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
        .flags = poolFlags,

        .maxSets = maxSets,
        .poolSizeCount = static_cast<uint32_t>(poolSizes.size()),
        .pPoolSizes = poolSizes.data(),
    };

    const auto result =
        vkCreateDescriptorPool(device, &poolInfo, nullptr, &this->_pool);

    if (result != VK_SUCCESS) {
        throw std::runtime_error(std::format(
            "Failed to create descriptor pool [{}]", string_VkResult(result)));
    }

    // register the pool for deletion later
    if (manager) {
        manager->register_deletor([device = device, pool = this->_pool] {
            vkDestroyDescriptorPool(device, pool, nullptr);
        });
    }

    // store device handle, deletion stack for later
    this->_device = device;
}

void DescriptorAllocator::reset_pool() const {
    if (this->_pool != VK_NULL_HANDLE) {
        vkResetDescriptorPool(this->_device, this->_pool, 0);
    }
}

VkDescriptorSet
DescriptorAllocator::allocate(const VkDescriptorSetLayout layout) const {
    VkDescriptorSetAllocateInfo allocInfo{};
    allocInfo = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,

        .descriptorPool = this->_pool,
        .descriptorSetCount = 1,
        .pSetLayouts = &layout,
    };

    // try to allocate the set
    VkDescriptorSet ds = VK_NULL_HANDLE;
    const auto result =
        vkAllocateDescriptorSets(this->_device, &allocInfo, &ds);
    if (result != VK_SUCCESS) {
        throw std::runtime_error(std::format(
            "Failed to allocate descriptor set [{}]", string_VkResult(result)));
    }

    return ds;
}

} // namespace vxn::vkutils
