#include "ImageBuilder.hpp"

#include <format>
#include <functional> // for function, bind
#include <stdexcept>  // for logic_error, runtime_error

namespace vxn::vkutils {

// for indexing _requiredOptions
enum : std::size_t { OPTION_FORMAT, OPTION_EXTENT };

AllocatedImage ImageBuilder::build() const {
    // check for all required options
    if (!this->_requiredOptions.all()) {
        throw std::logic_error(std::format(
            "Required options not set for ImageBuilder: {} {}",
            this->_requiredOptions.test(OPTION_FORMAT) ? "" : "format",
            this->_requiredOptions.test(OPTION_EXTENT) ? "" : "extent"));
    }

    // attempt to create object
    AllocatedImage image{};
    const auto result =
        vmaCreateImage(this->_allocator, &this->_createInfo, &this->_allocInfo,
                       &image.image, &image.allocation, nullptr);
    if (result != VK_SUCCESS) {
        throw std::runtime_error(std::format("Failed to create image [{}]",
                                             string_VkResult(result)));
    }

    // AllocatedImage stores a few key details for later
    image.extent = this->_createInfo.extent;
    image.format = this->_createInfo.format;

    // push delete functor
    if (this->_deletors) {
        this->_deletors->push(std::bind(vmaDestroyImage, this->_allocator,
                                        image.image, image.allocation));
    }

    return image;
}

/* Option Setters ----------------------------------------------------------- */

ImageBuilder& ImageBuilder::deletion_stack(
    std::shared_ptr<std::stack<std::function<void()>>> deletors) {
    this->_deletors = deletors;
    return *this;
}

/* Image Create Info -------------------------------------------------------- */

ImageBuilder& ImageBuilder::pNext(const void* pNext) {
    this->_createInfo.pNext = pNext;
    return *this;
}

ImageBuilder& ImageBuilder::flags(const VkImageCreateFlags flags) {
    this->_createInfo.flags = flags;
    return *this;
}

ImageBuilder& ImageBuilder::flag(const VkImageCreateFlagBits flag_bit) {
    this->_createInfo.flags |= flag_bit;
    return *this;
}

ImageBuilder& ImageBuilder::imageType(const VkImageType imageType) {
    this->_createInfo.imageType = imageType;
    return *this;
}

/* -- REQUIRED -- */
ImageBuilder& ImageBuilder::format(const VkFormat format) {
    this->_createInfo.format = format;
    this->_requiredOptions.set(OPTION_FORMAT);
    return *this;
}

/* -- REQUIRED -- */
ImageBuilder& ImageBuilder::extent(const VkExtent3D extent) {
    this->_createInfo.extent = extent;
    this->_requiredOptions.set(OPTION_EXTENT);
    return *this;
}

/* -- REQUIRED -- */
ImageBuilder& ImageBuilder::extent(const uint32_t width,
                                   const uint32_t height) {
    this->_createInfo.extent.width = width;
    this->_createInfo.extent.height = height;
    this->_requiredOptions.set(OPTION_EXTENT);
    return *this;
}

/* -- REQUIRED -- */
ImageBuilder& ImageBuilder::extent(const VkExtent2D extent) {
    this->extent(extent.width, extent.height);
    return *this;
}

ImageBuilder& ImageBuilder::mipLevels(const uint32_t mipLevels) {
    this->_createInfo.mipLevels = mipLevels;
    return *this;
}

ImageBuilder& ImageBuilder::arrayLayers(const uint32_t arrayLayers) {
    this->_createInfo.arrayLayers = arrayLayers;
    return *this;
}

ImageBuilder& ImageBuilder::samples(const VkSampleCountFlagBits samples) {
    this->_createInfo.samples = samples;
    return *this;
}

ImageBuilder& ImageBuilder::tiling(const VkImageTiling tiling) {
    this->_createInfo.tiling = tiling;
    return *this;
}

ImageBuilder& ImageBuilder::usage(const VkImageUsageFlags usage) {
    this->_createInfo.usage = usage;
    return *this;
}

ImageBuilder& ImageBuilder::usage(const VkImageUsageFlagBits usage_bit) {
    this->_createInfo.usage |= usage_bit;
    return *this;
}

ImageBuilder& ImageBuilder::sharingMode(const VkSharingMode sharingMode) {
    this->_createInfo.sharingMode = sharingMode;
    return *this;
}

ImageBuilder& ImageBuilder::sharingMode_exclusive() {
    this->sharingMode(VK_SHARING_MODE_EXCLUSIVE);
    return *this;
}

ImageBuilder& ImageBuilder::sharingMode_concurrent() {
    this->sharingMode(VK_SHARING_MODE_CONCURRENT);
    return *this;
}

ImageBuilder&
ImageBuilder::queueFamilyIndexCount(const uint32_t queueFamilyIndexCount) {
    this->_createInfo.queueFamilyIndexCount = queueFamilyIndexCount;
    return *this;
}

ImageBuilder&
ImageBuilder::pQueueFamilyIndices(const uint32_t* const pQueueFamilyIndices) {
    this->_createInfo.pQueueFamilyIndices = pQueueFamilyIndices;
    return *this;
}

ImageBuilder& ImageBuilder::queueFamilyIndices(
    const std::vector<uint32_t>& queueFamilyIndices) {
    this->_createInfo.queueFamilyIndexCount =
        static_cast<uint32_t>(queueFamilyIndices.size());
    this->_createInfo.pQueueFamilyIndices = queueFamilyIndices.data();
    return *this;
}

ImageBuilder& ImageBuilder::initialLayout(const VkImageLayout initialLayout) {
    this->_createInfo.initialLayout = initialLayout;
    return *this;
}

/* Allocation Create Info --------------------------------------------------- */

ImageBuilder& ImageBuilder::alloc_flags(const VmaAllocationCreateFlags flags) {
    this->_allocInfo.flags = flags;
    return *this;
}

ImageBuilder&
ImageBuilder::alloc_flag(const VmaAllocationCreateFlagBits flag_bit) {
    this->_allocInfo.flags |= flag_bit;
    return *this;
}

ImageBuilder& ImageBuilder::alloc_usage(const VmaMemoryUsage usage) {
    this->_allocInfo.usage = usage;
    return *this;
}

ImageBuilder&
ImageBuilder::alloc_requiredFlags(const VkMemoryPropertyFlags requiredFlags) {
    this->_allocInfo.requiredFlags = requiredFlags;
    return *this;
}

ImageBuilder& ImageBuilder::alloc_requiredFlag(
    const VkMemoryPropertyFlagBits requiredFlag_bit) {
    this->_allocInfo.requiredFlags |= requiredFlag_bit;
    return *this;
}

ImageBuilder&
ImageBuilder::alloc_preferredFlags(const VkMemoryPropertyFlags preferredFlags) {
    this->_allocInfo.preferredFlags = preferredFlags;
    return *this;
}

ImageBuilder& ImageBuilder::alloc_preferredFlag(
    const VkMemoryPropertyFlagBits preferredFlag_bit) {
    this->_allocInfo.preferredFlags |= preferredFlag_bit;
    return *this;
}

ImageBuilder&
ImageBuilder::alloc_memoryTypeBits(const uint32_t memoryTypeBits) {
    this->_allocInfo.memoryTypeBits = memoryTypeBits;
    return *this;
}

ImageBuilder& ImageBuilder::alloc_memoryTypeBit(const uint32_t memoryTypeBit) {
    this->_allocInfo.memoryTypeBits |= memoryTypeBit;
    return *this;
}

ImageBuilder& ImageBuilder::alloc_pool(const VmaPool pool) {
    this->_allocInfo.pool = pool;
    return *this;
}

ImageBuilder& ImageBuilder::alloc_pUserData(void* const pUserData) {
    this->_allocInfo.pUserData = pUserData;
    return *this;
}

ImageBuilder& ImageBuilder::alloc_priority(const float priority) {
    this->_allocInfo.priority = priority;
    return *this;
}

} // namespace vxn::vkutils
