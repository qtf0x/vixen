#include "ComputePipelineBuilder.hpp"

#include <format>
#include <functional> // for function, bind
#include <stdexcept>  // for runtime_error

namespace vxn::vkutils {

VkPipeline ComputePipelineBuilder::build() const {
    // attempt to create object
    VkPipeline pipeline = VK_NULL_HANDLE;
    const auto result = vkCreateComputePipelines(this->_device, VK_NULL_HANDLE,
                                                 1, &this->_createInfo,
                                                 this->_allocator, &pipeline);
    if (result != VK_SUCCESS) {
        throw std::runtime_error(std::format(
            "Failed to create compute pipeline [{}]", string_VkResult(result)));
    }

    // push delete functor
    if (this->_deletors) {
        this->_deletors->push(std::bind(vkDestroyPipeline, this->_device,
                                        pipeline, this->_allocator));
    }

    return pipeline;
}

/* Option Setters ----------------------------------------------------------- */

ComputePipelineBuilder&
ComputePipelineBuilder::allocator(const VkAllocationCallbacks* allocator) {
    this->_allocator = allocator;
    return *this;
}

ComputePipelineBuilder& ComputePipelineBuilder::deletion_stack(
    std::shared_ptr<std::stack<std::function<void()>>> deletors) {
    this->_deletors = deletors;
    return *this;
}

ComputePipelineBuilder&
ComputePipelineBuilder::flags(const VkPipelineCreateFlags flags) {
    this->_createInfo.flags = flags;
    return *this;
}

ComputePipelineBuilder&
ComputePipelineBuilder::flag(const VkPipelineCreateFlagBits flag_bit) {
    this->_createInfo.flags |= flag_bit;
    return *this;
}

ComputePipelineBuilder&
ComputePipelineBuilder::shader_module(const VkShaderModule module) {
    this->_createInfo.stage.module = module;
    return *this;
}

ComputePipelineBuilder&
ComputePipelineBuilder::layout(const VkPipelineLayout layout) {
    this->_createInfo.layout = layout;
    return *this;
}

ComputePipelineBuilder&
ComputePipelineBuilder::basePipelineHandle(const VkPipeline handle) {
    this->_createInfo.basePipelineHandle = handle;
    return *this;
}

ComputePipelineBuilder&
ComputePipelineBuilder::basePipelineIndex(const int32_t index) {
    this->_createInfo.basePipelineIndex = index;
    return *this;
}

} // namespace vxn::vkutils
