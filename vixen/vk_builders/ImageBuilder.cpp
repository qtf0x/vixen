/**
 * @file ImageBuilder.cpp
 * @author Vincent Marias <qtf0x@pm.me>
 * @brief Part of the VixEn rendering engine.
 *
 * @desc See ImageBuilder.hpp.
 */

#include "ImageBuilder.hpp"

#include <format>
#include <stdexcept> // for invalid_argument, logic_error, runtime_error

namespace vxn::vkutils {

// for indexing _requiredOptions
enum : uint32_t { OPTION_FORMAT, OPTION_EXTENT };

ImageBuilder::ImageBuilder(const VmaAllocator allocator)
    : _allocator{allocator} {
    if (!allocator) {
        throw std::invalid_argument("Invalid allocator passed to ImageBuilder");
    }
};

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
    VK_CHECK(vmaCreateImage(this->_allocator, &this->_createInfo,
                            &this->_allocInfo, &image.image, &image.allocation,
                            nullptr));

    // AllocatedImage stores a few key details for later
    image.extent = this->_createInfo.extent;
    image.format = this->_createInfo.format;

    // push delete functor
    if (this->_manager) {
        this->_manager->register_deletor([allocator = this->_allocator,
                                          image = image.image,
                                          allocation = image.allocation]() {
            vmaDestroyImage(allocator, image, allocation);
        });
    }

    return image;
}

/* Option Setters ----------------------------------------------------------- */

ImageBuilder&
ImageBuilder::managed_by(const std::shared_ptr<ObjectManager> manager) {
    this->_manager = manager;
    return *this;
}

ImageBuilder&
ImageBuilder::allocationInfo(const VmaAllocationCreateInfo allocInfo) {
    this->_allocInfo = allocInfo;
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
    this->_createInfo.extent = {width, height, 1};

    this->_requiredOptions.set(OPTION_EXTENT);
    return *this;
}

/* -- REQUIRED -- */
ImageBuilder& ImageBuilder::extent(const VkExtent2D extent) {
    this->_createInfo.extent = {extent.width, extent.height, 1};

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

ImageBuilder& ImageBuilder::exclusive_sharing() {
    this->_createInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    return *this;
}

ImageBuilder& ImageBuilder::concurrent_sharing() {
    this->_createInfo.sharingMode = VK_SHARING_MODE_CONCURRENT;
    return *this;
}

ImageBuilder&
ImageBuilder::queueFamilyIndices(const std::span<const uint32_t> indices) {
    // copy data so we don't rely on external memory
    this->_queueFamilyIndices.clear();
    this->_queueFamilyIndices.insert(this->_queueFamilyIndices.begin(),
                                     indices.cbegin(), indices.cend());

    this->_createInfo.queueFamilyIndexCount =
        static_cast<uint32_t>(this->_queueFamilyIndices.size());
    this->_createInfo.pQueueFamilyIndices = this->_queueFamilyIndices.data();
    return *this;
}

ImageBuilder& ImageBuilder::queueFamilyIndices(
    const std::initializer_list<const uint32_t> indices) {
    // copy values from temporary initializer list
    this->_queueFamilyIndices.clear();
    this->_queueFamilyIndices.insert(this->_queueFamilyIndices.begin(),
                                     indices.begin(), indices.end());

    this->_createInfo.queueFamilyIndexCount =
        static_cast<uint32_t>(this->_queueFamilyIndices.size());
    this->_createInfo.pQueueFamilyIndices = this->_queueFamilyIndices.data();
    return *this;
}

ImageBuilder& ImageBuilder::initialLayout(const VkImageLayout initialLayout) {
    this->_createInfo.initialLayout = initialLayout;
    return *this;
}

} // namespace vxn::vkutils
