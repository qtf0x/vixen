/**
 * @file PipelineLayoutBuilder.hpp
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
#include "ObjectManager.hpp"

#include <memory>    // for shared_ptr
#include <stdexcept> // for invalid_argument
#include <vector>

namespace vxn::vkutils {

class PipelineLayoutBuilder {
  public:
    PipelineLayoutBuilder(const VkDevice device) : _device{device} {
        if (!device) {
            throw std::invalid_argument(
                "Invalid device handle passed to PipelineLayoutBuilder");
        }
    };

    /**
     * Builds the VkPipelineLayout object by calling the appropriate driver
     * function. Checks for errors in object creation; throws if one occurs.
     * If a stack of deletors was provided previously, the appropriate functor
     * will be pushed onto it.
     */
    VkPipelineLayout build() const;

    /**
     * Sets an allocator callback to be used for object creation and
     * destruction.
     */
    PipelineLayoutBuilder& allocator(const VkAllocationCallbacks* allocator);

    /**
     * This object's lifetime will be managed by the specified object manager
     * (i.e., destruction will occur when the manager gets flushed).
     */
    PipelineLayoutBuilder&
    managed_by(const std::shared_ptr<ObjectManager> manager);

    /* Create Info ---------------------------------------------------------- */

    PipelineLayoutBuilder& flags(const VkPipelineLayoutCreateFlags flags);
    PipelineLayoutBuilder& flag(const VkPipelineLayoutCreateFlagBits flag_bit);

    PipelineLayoutBuilder&
    descriptor_set_layout(const VkDescriptorSetLayout layout);
    PipelineLayoutBuilder&
    descriptor_set_layouts(const std::vector<VkDescriptorSetLayout> layouts);

    PipelineLayoutBuilder& push_constant_range(const VkPushConstantRange range);
    PipelineLayoutBuilder&
    push_constant_ranges(const std::vector<VkPushConstantRange> ranges);
    PipelineLayoutBuilder& push_constant(const VkShaderStageFlags stages,
                                         const uint32_t size,
                                         const uint32_t offset = 0);

  private:
    /** Logical device to use for creation/deletion of object */
    VkDevice _device = VK_NULL_HANDLE;

    const VkAllocationCallbacks* _allocator = nullptr;
    std::shared_ptr<ObjectManager> _manager = nullptr;

    std::vector<VkDescriptorSetLayout> _layouts;
    std::vector<VkPushConstantRange> _ranges;

    void _update_layouts();
    void _update_ranges();

    /**
     * Default values for pipeline layout creation.
     */
    VkPipelineLayoutCreateInfo _createInfo = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .pNext = VK_NULL_HANDLE,
        .flags = 0,

        .setLayoutCount = 0,
        .pSetLayouts = nullptr,

        .pushConstantRangeCount = 0,
        .pPushConstantRanges = nullptr,
    };
};

} // namespace vxn::vkutils
