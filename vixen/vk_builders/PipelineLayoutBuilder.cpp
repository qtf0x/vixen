#include "PipelineLayoutBuilder.hpp"

#include "../Utils.hpp"

#include <format>
#include <functional> // for bind
#include <stdexcept>  // for logic_error, runtime_error

namespace vxn::vkutils {

VkPipelineLayout PipelineLayoutBuilder::build() const {
    // attempt to create object
    VkPipelineLayout pipelineLayout = VK_NULL_HANDLE;
    VK_CHECK(vkCreatePipelineLayout(this->_device, &this->_createInfo,
                                    this->_allocator, &pipelineLayout),
             "vkCreatePipelineLayout");

    // push delete functor
    if (this->_manager) {
        this->_manager->register_deletor(
            std::bind(vkDestroyPipelineLayout, this->_device, pipelineLayout,
                      this->_allocator));
    }

    return pipelineLayout;
}

/* Option Setters ----------------------------------------------------------- */

PipelineLayoutBuilder&
PipelineLayoutBuilder::allocator(const VkAllocationCallbacks* allocator) {
    this->_allocator = allocator;
    return *this;
}

PipelineLayoutBuilder& PipelineLayoutBuilder::managed_by(
    const std::shared_ptr<ObjectManager> manager) {
    this->_manager = manager;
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

PipelineLayoutBuilder&
PipelineLayoutBuilder::push_constant(const VkShaderStageFlags stages,
                                     const uint32_t size,
                                     const uint32_t offset /*= 0*/) {
    const VkPushConstantRange range = {
        .stageFlags = stages,
        .offset = offset,
        .size = size,
    };

    return this->push_constant_range(range);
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
