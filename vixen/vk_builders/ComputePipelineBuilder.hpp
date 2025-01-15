/**
 * @file ComputePipelineBuilder.hpp
 * @author Vincent Marias <qtf0x@pm.me>
 * @brief Part of the VixEn rendering engine.
 *
 * @desc This is a builder class to ease the pain of creating Vulkan objects. To
 * use it, construct an instance, call any desired and all required setters,
 * then call the build method. If all goes well, this final call will perform
 * the object creation and return the handle provided by the Vulkan driver. Most
 * often, this is all done on one line. Destroying the builder object, usually
 * by letting it go out of scope, is safe at any point during this process.
 */

#pragma once

#include "../vk_types.hpp"

#include <functional> // for function
#include <memory>     // for shared_ptr
#include <stack>
#include <stdexcept> // for invalid_argument
#include <vector>

namespace vxn::vkutils {

class ComputePipelineBuilder {
  public:
    ComputePipelineBuilder(const VkDevice device,
                           const VkShaderModule computeShader,
                           const VkPipelineLayout layout)
        : _device{device} {
        if (!device) {
            throw std::invalid_argument(
                "Invalid device handle passed to ComputePipelineBuilder");
        }

        if (!computeShader) {
            throw std::invalid_argument(
                "Invalid shader module passed to ComputePipelineBuilder");
        }

        if (!layout) {
            throw std::invalid_argument(
                "Invalid pipeline layout passed to ComputePipelineBuilder");
        }

        this->_createInfo.stage.module = computeShader;
        this->_createInfo.layout = layout;
    };

    /**
     * Builds the VkPipeline object by calling the appropriate driver
     * function. Checks for errors in object creation; throws if one occurs.
     * If a stack of deletors was provided previously, the appropriate functor
     * will be pushed onto it.
     */
    VkPipeline build() const;

    /**
     * Sets an allocator callback to be used for object creation and
     * destruction.
     */
    ComputePipelineBuilder& allocator(const VkAllocationCallbacks* allocator);

    /**
     * Sets a stack of deletor functors to which an appropriate deletor for this
     * object will be pushed upon calling ComputePipelineBuilder::build. This
     * class will access the stack through a shared_ptr object.
     */
    ComputePipelineBuilder&
    deletion_stack(std::shared_ptr<std::stack<std::function<void()>>> deletors);

    /* Create Info ---------------------------------------------------------- */

    ComputePipelineBuilder& flags(const VkPipelineCreateFlags flags);
    ComputePipelineBuilder& flag(const VkPipelineCreateFlagBits flag_bit);

    ComputePipelineBuilder& shader_module(const VkShaderModule module);
    ComputePipelineBuilder& layout(const VkPipelineLayout layout);

    ComputePipelineBuilder& basePipelineHandle(const VkPipeline handle);
    ComputePipelineBuilder& basePipelineIndex(const int32_t index);

  private:
    /** Logical device to use for creation/deletion of object */
    VkDevice _device = VK_NULL_HANDLE;

    const VkAllocationCallbacks* _allocator = VK_NULL_HANDLE;
    std::shared_ptr<std::stack<std::function<void()>>> _deletors;

    /**
     * Default values for pipeline layout creation.
     */
    VkComputePipelineCreateInfo _createInfo = {
        .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
        .pNext = VK_NULL_HANDLE,
        .flags = 0,

        // the compute shader stage
        .stage =
            {
                .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
                .pNext = VK_NULL_HANDLE,

                .stage = VK_SHADER_STAGE_COMPUTE_BIT,
                .module = VK_NULL_HANDLE, // required
                .pName = "main",

                .pSpecializationInfo = VK_NULL_HANDLE,
            },

        .layout = VK_NULL_HANDLE, // required

        // for pipeline derivation
        .basePipelineHandle = VK_NULL_HANDLE,
        .basePipelineIndex = 0,
    };
};

} // namespace vxn::vkutils
