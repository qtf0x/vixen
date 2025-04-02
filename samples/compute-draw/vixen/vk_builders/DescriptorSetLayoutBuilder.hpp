/**
 * @file DescriptorSetLayoutBuilder.hpp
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

#include <bitset>
#include <functional> // for function
#include <memory>     // for shared_ptr
#include <stack>
#include <stdexcept> // for invalid_argument
#include <vector>

namespace vxn::vkutils {

class DescriptorSetLayoutBuilder {
  public:
    DescriptorSetLayoutBuilder(const VkDevice device) : _device{device} {
        if (!device) {
            throw std::invalid_argument(
                "Invalid device handle passed to DescriptorSetLayoutBuilder");
        }
    };

    /**
     * Builds the VkDescriptorSetLayout object by calling the appropriate driver
     * function. Checks for errors in object creation; throws if one occurs. If
     * a stack of deletors was provided previously, the appropriate functor will
     * be pushed onto it.
     */
    VkDescriptorSetLayout build() const;

    /**
     * Sets an allocator callback to be used for object creation and
     * destruction.
     */
    DescriptorSetLayoutBuilder&
    allocator(const VkAllocationCallbacks* allocator);

    /**
     * Sets a stack of deletor functors to which an appropriate deletor for this
     * object will be pushed upon calling DescriptorSetLayoutBuilder::build.
     * This class will access the stack through a shared_ptr object.
     */
    DescriptorSetLayoutBuilder&
    deletion_stack(std::shared_ptr<std::stack<std::function<void()>>> deletors);

    /* Create Info ---------------------------------------------------------- */

    DescriptorSetLayoutBuilder& pNext(const void* pNext);
    DescriptorSetLayoutBuilder&
    flags(const VkDescriptorSetLayoutCreateFlags flags);
    DescriptorSetLayoutBuilder&
    flag(const VkDescriptorSetLayoutCreateFlagBits flag_bit);

    DescriptorSetLayoutBuilder&
    bindings(const std::vector<VkDescriptorSetLayoutBinding> bindings);
    DescriptorSetLayoutBuilder&
    add_binding(const VkDescriptorSetLayoutBinding binding);
    DescriptorSetLayoutBuilder&
    add_binding(const uint32_t binding, const VkDescriptorType descriptorType,
                const VkShaderStageFlags stageFlags = VK_SHADER_STAGE_ALL,
                const uint32_t descriptorCount = 1,
                const VkSampler* pImmutableSamplers = VK_NULL_HANDLE);
    DescriptorSetLayoutBuilder& clear_bindings();

  private:
    /** Logical device to use for creation/deletion of object */
    VkDevice _device = VK_NULL_HANDLE;

    const VkAllocationCallbacks* _allocator = VK_NULL_HANDLE;
    std::shared_ptr<std::stack<std::function<void()>>> _deletors;

    /** Bindings descriptions to include in layout. */
    std::vector<VkDescriptorSetLayoutBinding> _bindings;

    /** Helper to extract binding count/data from internal vector. */
    void _update_bindings();

    /**
     * Default values for image view creation. Some members are required to
     * be set by the user before calling DescriptorSetLayoutBuilder::build;
     * others have reasonable defaults and are thus optional.
     */
    VkDescriptorSetLayoutCreateInfo _createInfo = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
        .pNext = VK_NULL_HANDLE,
        .flags = 0,

        // will be pretty useless if you don't set these lmao
        .bindingCount = 0,
        .pBindings = VK_NULL_HANDLE,
    };
};

} // namespace vxn::vkutils
