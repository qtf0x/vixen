#include "AllocationBuilder.hpp"

namespace vxn::vkutils {

VmaAllocationCreateInfo AllocationBuilder::build() const {
    return this->_allocInfo;
}

AllocationBuilder&
AllocationBuilder::flags(const VmaAllocationCreateFlags flags) {
    this->_allocInfo.flags = flags;
    return *this;
}

AllocationBuilder&
AllocationBuilder::flag(const VmaAllocationCreateFlagBits flag_bit) {
    this->_allocInfo.flags |= flag_bit;
    return *this;
}

AllocationBuilder& AllocationBuilder::usage(const VmaMemoryUsage usage) {
    this->_allocInfo.usage = usage;
    return *this;
}

AllocationBuilder&
AllocationBuilder::requiredFlags(const VkMemoryPropertyFlags requiredFlags) {
    this->_allocInfo.requiredFlags = requiredFlags;
    return *this;
}

AllocationBuilder& AllocationBuilder::requiredFlag(
    const VkMemoryPropertyFlagBits requiredFlag_bit) {
    this->_allocInfo.requiredFlags |= requiredFlag_bit;
    return *this;
}

AllocationBuilder&
AllocationBuilder::preferredFlags(const VkMemoryPropertyFlags preferredFlags) {
    this->_allocInfo.preferredFlags = preferredFlags;
    return *this;
}

AllocationBuilder& AllocationBuilder::preferredFlag(
    const VkMemoryPropertyFlagBits preferredFlag_bit) {
    this->_allocInfo.preferredFlags |= preferredFlag_bit;
    return *this;
}

AllocationBuilder&
AllocationBuilder::memoryTypeBits(const uint32_t memoryTypeBits) {
    this->_allocInfo.memoryTypeBits = memoryTypeBits;
    return *this;
}

AllocationBuilder&
AllocationBuilder::memoryTypeBit(const uint32_t memoryTypeBit) {
    this->_allocInfo.memoryTypeBits |= memoryTypeBit;
    return *this;
}

AllocationBuilder& AllocationBuilder::pool(const VmaPool pool) {
    this->_allocInfo.pool = pool;
    return *this;
}

AllocationBuilder& AllocationBuilder::pUserData(void* const pUserData) {
    this->_allocInfo.pUserData = pUserData;
    return *this;
}

AllocationBuilder& AllocationBuilder::priority(const float priority) {
    this->_allocInfo.priority = priority;
    return *this;
}

} // namespace vxn::vkutils
