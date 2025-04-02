/**
 * @file AllocatedObject.tpp
 * @author Vincent Marias <qtf0x@pm.me>
 * @brief Part of the VixEn rendering engine.
 *
 * @desc
 * @copyright (c) 2025 Vincent Marias. All rights reserved.
 */

#pragma once

#include "../vk_types.hpp"

#include <stdexcept> // for invalid_argument

namespace vxn::vkutils {

template <class T>
class AllocatedObject {
  public:
    explicit AllocatedObject(VmaAllocator allocator);
    virtual ~AllocatedObject() = default;

    virtual T& alloc_flags(VmaAllocationCreateFlags flags);
    virtual T& memory_usage(VmaMemoryUsage usage);
    virtual T& memory_guarantee(VkMemoryPropertyFlags properties);
    virtual T& memory_prefer(VkMemoryPropertyFlags properties);

  protected:
    /** Allocator to use for object creation/deletion. */
    VmaAllocator _allocator = nullptr;

    VmaAllocationCreateInfo _allocInfo = {
        .usage = VMA_MEMORY_USAGE_UNKNOWN,
        .pool = VK_NULL_HANDLE,
    };

    /** Force the derived class to implement a way for us to return it. */
    virtual T& _return_this() = 0;
};

template <class T>
AllocatedObject<T>::AllocatedObject(VmaAllocator const allocator)
    : _allocator(allocator) {
    if (!allocator) {
        throw std::invalid_argument(
            "Invalid allocator passed to AllocatedObject");
    }
};

template <class T>
T& AllocatedObject<T>::alloc_flags(const VmaAllocationCreateFlags flags) {
    this->_allocInfo.flags = flags;
    return this->_return_this();
}

template <class T>
T& AllocatedObject<T>::memory_usage(const VmaMemoryUsage usage) {
    // some VMA usage flags are deprecated; we'll just specify the memory
    // properties directly
    switch (usage) {
    case VMA_MEMORY_USAGE_GPU_ONLY: // for fast device access
        this->memory_prefer(VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
        break;
    case VMA_MEMORY_USAGE_CPU_ONLY: // for fast host access
        this->memory_guarantee(VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                               VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
        break;
    case VMA_MEMORY_USAGE_CPU_TO_GPU: // for host -> device uploads
        this->memory_guarantee(VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT);
        this->memory_prefer(VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
        break;
    case VMA_MEMORY_USAGE_GPU_TO_CPU: // for device -> host downloads
        this->memory_guarantee(VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT);
        this->memory_prefer(VK_MEMORY_PROPERTY_HOST_CACHED_BIT);
        break;
    default:
        this->_allocInfo.usage = usage;
    };

    return this->_return_this();
}

template <class T>
T& AllocatedObject<T>::memory_guarantee(
    const VkMemoryPropertyFlags properties) {
    this->_allocInfo.requiredFlags = properties;
    return this->_return_this();
}

template <class T>
T& AllocatedObject<T>::memory_prefer(const VkMemoryPropertyFlags properties) {
    this->_allocInfo.preferredFlags = properties;
    return this->_return_this();
}

} // namespace vxn::vkutils
