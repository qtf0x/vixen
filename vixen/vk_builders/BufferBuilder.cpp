/**
 * @file BufferBuilder.cpp
 * @author Vincent Marias <qtf0x@pm.me>
 * @brief Part of the VixEn rendering engine.
 *
 * @desc See BufferBuilder.hpp.
 */

#include "BufferBuilder.hpp"

#include <format>
#include <functional>
#include <stdexcept> // for invalid_argument

namespace vxn::vkutils {

BufferBuilder::BufferBuilder(VmaAllocator const allocator)
    : AllocatedObject(allocator) {}

AllocatedBuffer BufferBuilder::build() const {
    if (this->_createInfo.size <= 0) {
        throw std::invalid_argument("Cannot allocate a buffer of size 0");
    }

    // attempt to create object
    AllocatedBuffer buffer{};
    VK_CHECK(vmaCreateBuffer(this->_allocator, &this->_createInfo,
                             &this->_allocInfo, &buffer.buffer,
                             &buffer.allocation, &buffer.allocationInfo));

    // push delete functor
    if (this->_manager) {
        this->_manager->register_deletor([allocator = this->_allocator,
                                          buffer = buffer.buffer,
                                          allocation = buffer.allocation] {
            vmaDestroyBuffer(allocator, buffer, allocation);
        });
    }

    return buffer;
}

/* Miscellany --------------------------------------------------------------- */

BufferBuilder& BufferBuilder::managed_by(ObjectManager& manager) {
    this->_manager = &manager;
    return *this;
}

BufferBuilder& BufferBuilder::_return_this() { return *this; }

/* Create Info -------------------------------------------------------------- */

BufferBuilder& BufferBuilder::pNext(const void* const pNext) {
    // this is an external pointer, user better know where it is
    this->_createInfo.pNext = pNext;
    return *this;
}

BufferBuilder& BufferBuilder::flags(const VkBufferCreateFlags flags) {
    this->_createInfo.flags = flags;
    return *this;
}

BufferBuilder& BufferBuilder::size(const VkDeviceSize size) {
    this->_createInfo.size = size;
    return *this;
}

BufferBuilder& BufferBuilder::usage(const VkBufferUsageFlags usage) {
    this->_createInfo.usage = usage;
    return *this;
}

BufferBuilder& BufferBuilder::share_concurrent(
    const std::span<const uint32_t> queueFamilyIndices) {
    this->_createInfo.sharingMode = VK_SHARING_MODE_CONCURRENT;

    // copy the data so we don't rely on external memory
    this->_queueFamilyIndices.insert(this->_queueFamilyIndices.begin(),
                                     queueFamilyIndices.cbegin(),
                                     queueFamilyIndices.cend());

    // update size/pointer in create info
    this->_createInfo.queueFamilyIndexCount =
        static_cast<uint32_t>(this->_queueFamilyIndices.size());
    this->_createInfo.pQueueFamilyIndices = this->_queueFamilyIndices.data();

    return *this;
}

BufferBuilder& BufferBuilder::share_concurrent(
    const std::initializer_list<const uint32_t> queueFamilyIndices) {
    // construct span over initializer list (for API convenience)
    return this->share_concurrent(
        {queueFamilyIndices.begin(), queueFamilyIndices.end()});
}

} // namespace vxn::vkutils
