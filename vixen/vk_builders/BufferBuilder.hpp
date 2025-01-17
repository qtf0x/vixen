/**
 * @file BufferBuilder.hpp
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

#include <bitset>
#include <memory>    // for shared_ptr
#include <stdexcept> // for invalid_argument

namespace vxn::vkutils {

class BufferBuilder {
  public:
    BufferBuilder(const VmaAllocator allocator) : _allocator{allocator} {
        if (!allocator) {
            throw std::invalid_argument(
                "Invalid allocator passed to BufferBuilder");
        }
    };

    /**
     * Builds the VkBuffer object by calling the appropriate VMA function.
     * Checks for errors in object creation; throws if one occurs. Will also
     * throw if one of the required options isn't set, and error message will
     * describe which one was missed. If a stack of deletors was provided
     * previously, the appropriate functor will be pushed onto it.
     */
    AllocatedBuffer build() const;

    /**
     * This object's lifetime will be managed by the specified object manager
     * (i.e., destruction will occur when the manager gets flushed).
     */
    BufferBuilder& managed_by(const std::shared_ptr<ObjectManager> manager);

    /**
     * Use this if you need custom allocation flags.
     */
    BufferBuilder& allocationInfo(const VmaAllocationCreateInfo allocInfo);

    /* Image Create Info ---------------------------------------------------- */

    BufferBuilder& pNext(const void* pNext);
    BufferBuilder& flags(const VkBufferCreateFlags flags);

    BufferBuilder& size(const VkDeviceSize size);
    BufferBuilder& usage(const VkBufferUsageFlags usage);

    BufferBuilder&
    share_concurrent(const std::span<const uint32_t> queueFamilyIndices);
    BufferBuilder& share_concurrent(const uint32_t queueFamilyIndex);

    BufferBuilder& alloc_flags(const VmaAllocationCreateFlags flags);
    BufferBuilder& memory_usage(const VmaMemoryUsage usage);
    BufferBuilder& memory_guarantee(const VkMemoryPropertyFlags properties);
    BufferBuilder& memory_prefer(const VkMemoryPropertyFlags properties);

  private:
    /** Allocator to use for object creation/deletion. */
    VmaAllocator _allocator = nullptr;
    std::shared_ptr<ObjectManager> _manager = nullptr;

    /** Used to track whether the three required options have been set. */
    std::bitset<2> _requiredOptions{false};

    std::vector<uint32_t> _queueFamilyIndices;
    void _update_indices();

    VmaAllocationCreateInfo _allocInfo = {
        .usage = VMA_MEMORY_USAGE_UNKNOWN,
        .pool = VK_NULL_HANDLE,
    };

    /**
     * Default values for buffer creation. Some members are required to be
     * set by the user before calling BufferBuilder::build; others have
     * reasonable defaults and are thus optional.
     */
    VkBufferCreateInfo _createInfo = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
        .pNext = nullptr,
        .flags = 0,

        .size = 0,                                   // required
        .usage = VK_BUFFER_USAGE_FLAG_BITS_MAX_ENUM, // required

        .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
        .queueFamilyIndexCount = 0,
        .pQueueFamilyIndices = nullptr,
    };
};

} // namespace vxn::vkutils
