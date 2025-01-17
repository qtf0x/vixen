#include "BufferBuilder.hpp"

#include <format>
#include <functional> // for bind
#include <stdexcept>  // for logic_error, runtime_error

namespace vxn::vkutils {

// for indexing _requiredOptions
enum : bool { OPTION_SIZE, OPTION_USAGE };

AllocatedBuffer BufferBuilder::build() const {
    // check for all required options
    if (!this->_requiredOptions.all()) {
        throw std::logic_error(std::format(
            "Required options not set for BufferBuilder: {} {}",
            this->_requiredOptions.test(OPTION_SIZE) ? "" : "size",
            this->_requiredOptions.test(OPTION_USAGE) ? "" : "usage"));
    }

    // attempt to create object
    AllocatedBuffer buffer{};
    VK_CHECK(vmaCreateBuffer(this->_allocator, &this->_createInfo,
                             &this->_allocInfo, &buffer.buffer,
                             &buffer.allocation, &buffer.allocationInfo),
             "vmaCreateBuffer");

    // push delete functor
    if (this->_manager) {
        this->_manager->register_deletor(
            std::bind(vmaDestroyBuffer, this->_allocator, buffer.buffer,
                      buffer.allocation));
    }

    return buffer;
}

/* Option Setters ----------------------------------------------------------- */

BufferBuilder&
BufferBuilder::managed_by(const std::shared_ptr<ObjectManager> manager) {
    this->_manager = manager;
    return *this;
}

BufferBuilder&
BufferBuilder::allocationInfo(const VmaAllocationCreateInfo allocInfo) {
    this->_allocInfo = allocInfo;
    return *this;
}

/* Image Create Info -------------------------------------------------------- */

BufferBuilder& BufferBuilder::pNext(const void* pNext) {
    this->_createInfo.pNext = pNext;
    return *this;
}

BufferBuilder& BufferBuilder::flags(const VkBufferCreateFlags flags) {
    this->_createInfo.flags |= flags;
    return *this;
}

BufferBuilder& BufferBuilder::size(const VkDeviceSize size) {
    this->_createInfo.size = size;
    this->_requiredOptions.set(OPTION_SIZE);

    return *this;
}

BufferBuilder& BufferBuilder::usage(const VkBufferUsageFlags usage) {
    this->_createInfo.usage |= usage;
    this->_requiredOptions.set(OPTION_USAGE);

    return *this;
}

BufferBuilder& BufferBuilder::share_concurrent(
    const std::span<const uint32_t> queueFamilyIndices) {
    this->_createInfo.sharingMode = VK_SHARING_MODE_CONCURRENT;
    this->_queueFamilyIndices.insert(this->_queueFamilyIndices.begin(),
                                     queueFamilyIndices.cbegin(),
                                     queueFamilyIndices.cend());
    this->_update_indices();

    return *this;
}

BufferBuilder&
BufferBuilder::share_concurrent(const uint32_t queueFamilyIndex) {
    this->_createInfo.sharingMode = VK_SHARING_MODE_CONCURRENT;
    this->_queueFamilyIndices.push_back(queueFamilyIndex);
    this->_update_indices();

    return *this;
}

BufferBuilder&
BufferBuilder::alloc_flags(const VmaAllocationCreateFlags flags) {
    this->_allocInfo.flags |= flags;
    return *this;
}

BufferBuilder& BufferBuilder::memory_usage(const VmaMemoryUsage usage) {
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
    otherwise:
        this->_allocInfo.usage = usage;
    };

    return *this;
}

BufferBuilder&
BufferBuilder::memory_guarantee(const VkMemoryPropertyFlags properties) {
    this->_allocInfo.requiredFlags |= properties;
    return *this;
}

BufferBuilder&
BufferBuilder::memory_prefer(const VkMemoryPropertyFlags properties) {
    this->_allocInfo.preferredFlags |= properties;
    return *this;
}

void BufferBuilder::_update_indices() {
    this->_createInfo.queueFamilyIndexCount =
        static_cast<uint32_t>(this->_queueFamilyIndices.size());
    this->_createInfo.pQueueFamilyIndices = this->_queueFamilyIndices.data();
}

} // namespace vxn::vkutils
