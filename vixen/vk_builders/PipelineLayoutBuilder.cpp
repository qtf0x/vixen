#include "PipelineLayoutBuilder.hpp"

#include "../Utils.hpp"

#include <format>
#include <functional> // for function, bind
#include <stdexcept>  // for logic_error, runtime_error

namespace vxn::vkutils {

VkPipelineLayout PipelineLayoutBuilder::build() const {
    // attempt to create object
    VkPipelineLayout pipelineLayout = VK_NULL_HANDLE;
    const auto result = vkCreatePipelineLayout(
        this->_device, &this->_createInfo, this->_allocator, &pipelineLayout);
    if (result != VK_SUCCESS) {
        throw std::runtime_error(std::format(
            "Failed to create pipeline layout [{}]", string_VkResult(result)));
    }

    // push delete functor
    if (this->_deletors) {
        this->_deletors->push(std::bind(vkDestroyPipelineLayout, this->_device,
                                        pipelineLayout, this->_allocator));
    }

    return pipelineLayout;
}

/* Option Setters ----------------------------------------------------------- */

PipelineLayoutBuilder&
PipelineLayoutBuilder::allocator(const VkAllocationCallbacks* allocator) {
    this->_allocator = allocator;
    return *this;
}

PipelineLayoutBuilder& PipelineLayoutBuilder::deletion_stack(
    std::shared_ptr<std::stack<std::function<void()>>> deletors) {
    this->_deletors = deletors;
    return *this;
}

PipelineLayoutBuilder&
PipelineLayoutBuilder::flags(const VkPipelineLayoutCreateFlags flags) {
    this->_createInfo.flags = flags;
    return *this;
}

PipelineLayoutBuilder&
PipelineLayoutBuilder::flag(const VkPipelineLayoutCreateFlagBits flag_bit) {
    this->_createInfo.flags |= flag_bit;
    return *this;
}

PipelineLayoutBuilder& PipelineLayoutBuilder::descriptor_set_layout(
    const VkDescriptorSetLayout layout) {
    this->_layouts.push_back(layout);
    this->_update_layouts();

    return *this;
}

PipelineLayoutBuilder& PipelineLayoutBuilder::descriptor_set_layouts(
    const std::vector<VkDescriptorSetLayout> layouts) {
    this->_layouts.insert(this->_layouts.end(), layouts.cbegin(),
                          layouts.cend());
    this->_update_layouts();

    return *this;
}

PipelineLayoutBuilder&
PipelineLayoutBuilder::push_constant_range(const VkPushConstantRange range) {
    this->_ranges.push_back(range);
    this->_update_ranges();

    return *this;
}

PipelineLayoutBuilder& PipelineLayoutBuilder::push_constant_ranges(
    const std::vector<VkPushConstantRange> ranges) {
    this->_ranges.insert(this->_ranges.end(), ranges.cbegin(), ranges.cend());
    this->_update_ranges();

    return *this;
}

// private helper
void PipelineLayoutBuilder::_update_layouts() {
    this->_createInfo.setLayoutCount =
        static_cast<uint32_t>(this->_layouts.size());
    this->_createInfo.pSetLayouts = this->_layouts.data();
}

// private helper
void PipelineLayoutBuilder::_update_ranges() {
    this->_createInfo.pushConstantRangeCount =
        static_cast<uint32_t>(this->_ranges.size());
    this->_createInfo.pPushConstantRanges = this->_ranges.data();
}

} // namespace vxn::vkutils
