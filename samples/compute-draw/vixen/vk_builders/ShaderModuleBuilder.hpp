/**
 * @file ShaderModuleBuilder.hpp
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
#include <filesystem> // for path
#include <functional> // for function
#include <memory>     // for shared_ptr
#include <stack>
#include <stdexcept> // for invalid_argument

#include <cstddef> // for byte

namespace vxn::vkutils {

class ShaderModuleBuilder {
  public:
    ShaderModuleBuilder(const VkDevice device,
                        const std::filesystem::path& spirvLoc)
        : _device{device}, _spirvLoc{spirvLoc} {
        if (!device || spirvLoc.empty()) {
            throw std::invalid_argument(
                "Invalid device handle or SPIR-V filepath passed to "
                "ShaderModuleBuilder");
        }

        this->_update_shader_code();
    };

    /**
     * Builds the VkShaderModule object by calling the appropriate driver
     * function. Checks for errors in object creation; throws if one occurs.
     * If a stack of deletors was provided previously, the appropriate functor
     * will be pushed onto it.
     */
    VkShaderModule build() const;

    /**
     * Sets an allocator callback to be used for object creation and
     * destruction.
     */
    ShaderModuleBuilder& allocator(const VkAllocationCallbacks* allocator);

    /**
     * Sets a stack of deletor functors to which an appropriate deletor for this
     * object will be pushed upon calling ShaderModuleBuilder::build. This class
     * will access the stack through a shared_ptr object.
     */
    ShaderModuleBuilder&
    deletion_stack(std::shared_ptr<std::stack<std::function<void()>>> deletors);

    /* Create Info ---------------------------------------------------------- */

    ShaderModuleBuilder& pNext(const void* pNext);

    ShaderModuleBuilder& spirvLoc(const std::filesystem::path& spirvLoc);

  private:
    /** Logical device to use for creation/deletion of object */
    VkDevice _device = VK_NULL_HANDLE;

    /** Path to compiled SPIR-V shader bytecode. */
    std::filesystem::path _spirvLoc;

    const VkAllocationCallbacks* _allocator = VK_NULL_HANDLE;
    std::shared_ptr<std::stack<std::function<void()>>> _deletors;

    std::vector<std::byte> _shaderCode;
    void _update_shader_code();

    /**
     * Default values for shader module creation.
     */
    VkShaderModuleCreateInfo _createInfo = {
        .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
        .pNext = VK_NULL_HANDLE,
        .flags = 0,

        .codeSize = 0,
        .pCode = nullptr,
    };
};

} // namespace vxn::vkutils
