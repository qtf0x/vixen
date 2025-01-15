#include "DescriptorAllocator.hpp"

#include <format>
#include <stdexcept> // for runtime_error

namespace vxn::vkutils {

void DescriptorAllocator::init_pool(
    const VkDevice device, const uint32_t maxSets,
    const std::span<const PoolSizeRatio> poolRatios,
    std::shared_ptr<std::stack<std::function<void()>>> deletors /*= nullptr*/,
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
    if (deletors) {
        deletors->push(
            std::bind(vkDestroyDescriptorPool, device, this->_pool, nullptr));
    }

    // store device handle, deletion stack for later
    this->_device = device;
    this->_deletors = deletors;
}

void DescriptorAllocator::reset_pool() {
    if (this->_pool) {
        vkResetDescriptorPool(this->_device, this->_pool, 0);
    }
}

VkDescriptorSet
DescriptorAllocator::allocate(const VkDescriptorSetLayout layout) {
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
