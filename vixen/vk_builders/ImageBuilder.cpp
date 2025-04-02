/**
 * @file ImageBuilder.cpp
 * @author Vincent Marias <qtf0x@pm.me>
 * @brief Part of the VixEn rendering engine.
 *
 * @desc See ImageBuilder.hpp.
 */

#include "ImageBuilder.hpp"

#include <format>
#include <stdexcept> // for invalid_argument

namespace vxn::vkutils {

ImageBuilder::ImageBuilder(const VmaAllocator allocator)
    : AllocatedObject(allocator) {};

AllocatedImage ImageBuilder::build() const {
    if (this->_createInfo.format == VK_FORMAT_UNDEFINED) {
        throw std::invalid_argument(
            "Cannot allocate image with undefined format");
    }
    if (this->_createInfo.extent.width <= 0 ||
        this->_createInfo.extent.height <= 0) {
        throw std::invalid_argument("Cannot allocate image with 0-dimensions");
    }

    // attempt to create object
    AllocatedImage image{};
    VK_CHECK(vmaCreateImage(this->_allocator, &this->_createInfo,
                            &this->_allocInfo, &image.image, &image.allocation,
                            nullptr));

    // AllocatedImage stores a few key details for later
    image.extent = this->_createInfo.extent;
    image.format = this->_createInfo.format;
    image.samples = this->_createInfo.samples;
    image.mipLevels = this->_createInfo.mipLevels;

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

/* Miscellany --------------------------------------------------------------- */

ImageBuilder& ImageBuilder::managed_by(ObjectManager& manager) {
    this->_manager = &manager;
    return *this;
}

ImageBuilder& ImageBuilder::_return_this() { return *this; }

/* Image Create Info -------------------------------------------------------- */

ImageBuilder& ImageBuilder::pNext(const void* pNext) {
    this->_createInfo.pNext = pNext;
    return *this;
}

ImageBuilder& ImageBuilder::flags(const VkImageCreateFlags flags) {
    this->_createInfo.flags = flags;
    return *this;
}

ImageBuilder& ImageBuilder::type(const VkImageType type) {
    this->_createInfo.imageType = type;
    return *this;
}

ImageBuilder& ImageBuilder::format(const VkFormat format) {
    this->_createInfo.format = format;
    return *this;
}

ImageBuilder& ImageBuilder::extent(const VkExtent3D extent) {
    this->_createInfo.extent = extent;
    return *this;
}

ImageBuilder& ImageBuilder::extent(const uint32_t width,
                                   const uint32_t height) {
    this->_createInfo.extent = {width, height, 1};
    return *this;
}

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

ImageBuilder& ImageBuilder::share_concurrent(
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

ImageBuilder& ImageBuilder::share_concurrent(
    const std::initializer_list<const uint32_t> queueFamilyIndices) {
    // construct span over initializer list (for API convenience)
    return this->share_concurrent(
        {queueFamilyIndices.begin(), queueFamilyIndices.end()});
}

ImageBuilder& ImageBuilder::initialLayout(const VkImageLayout initialLayout) {
    this->_createInfo.initialLayout = initialLayout;
    return *this;
}

} // namespace vxn::vkutils
