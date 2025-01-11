#include "ImageViewBuilder.hpp"

#include <format>
#include <functional> // for function, bind
#include <stdexcept>  // for logic_error, runtime_error

namespace vxn::vkutils {

// for indexing _requiredOptions
enum : std::size_t { OPTION_IMAGE, OPTION_FORMAT, OPTION_ASPECT };

VkImageView ImageViewBuilder::build() const {
    // check for all required options
    if (!this->_requiredOptions.all()) {
        throw std::logic_error(std::format(
            "Required options not set for ImageViewBuilder: {} {} {}",
            this->_requiredOptions.test(OPTION_IMAGE) ? "" : "image",
            this->_requiredOptions.test(OPTION_FORMAT) ? "" : "format",
            this->_requiredOptions.test(OPTION_ASPECT) ? "" : "aspect"));
    }

    // attempt to create object
    VkImageView imageView = VK_NULL_HANDLE;
    const auto result = vkCreateImageView(this->_device, &this->_createInfo,
                                          this->_allocator, &imageView);
    if (result != VK_SUCCESS) {
        throw std::runtime_error(std::format("Failed to create image view [{}]",
                                             string_VkResult(result)));
    }

    // push delete functor
    if (this->_deletors) {
        this->_deletors->push(std::bind(vkDestroyImageView, this->_device,
                                        imageView, this->_allocator));
    }

    return imageView;
}

/* Option Setters ----------------------------------------------------------- */

/* -- REQUIRED -- */
ImageViewBuilder& ImageViewBuilder::allocatedImage(const AllocatedImage image) {
    this->_createInfo.format = image.format;
    this->_requiredOptions.set(OPTION_FORMAT);
    this->_createInfo.image = image.image;
    this->_requiredOptions.set(OPTION_IMAGE);

    return *this;
}

ImageViewBuilder&
ImageViewBuilder::allocator(const VkAllocationCallbacks* allocator) {
    this->_allocator = allocator;
    return *this;
}

ImageViewBuilder& ImageViewBuilder::deletion_stack(
    std::shared_ptr<std::stack<std::function<void()>>> deletors) {
    this->_deletors = deletors;
    return *this;
}

ImageViewBuilder& ImageViewBuilder::pNext(const void* pNext) {
    this->_createInfo.pNext = pNext;
    return *this;
}

ImageViewBuilder& ImageViewBuilder::flags(const VkImageViewCreateFlags flags) {
    this->_createInfo.flags = flags;
    return *this;
}

ImageViewBuilder&
ImageViewBuilder::flag(const VkImageViewCreateFlagBits flag_bit) {
    this->_createInfo.flags |= flag_bit;
    return *this;
}

/* -- REQUIRED -- */
ImageViewBuilder& ImageViewBuilder::image(const VkImage image) {
    this->_createInfo.image = image;
    this->_requiredOptions.set(OPTION_IMAGE);
    return *this;
}

ImageViewBuilder& ImageViewBuilder::viewType(const VkImageViewType viewType) {
    this->_createInfo.viewType = viewType;
    return *this;
}

/* -- REQUIRED -- */
ImageViewBuilder& ImageViewBuilder::format(const VkFormat format) {
    this->_createInfo.format = format;
    this->_requiredOptions.set(OPTION_FORMAT);
    return *this;
}

ImageViewBuilder&
ImageViewBuilder::components(const VkComponentMapping components) {
    this->_createInfo.components = components;
    return *this;
}

ImageViewBuilder& ImageViewBuilder::subresourceRange(
    const VkImageSubresourceRange subresourceRange) {
    this->_createInfo.subresourceRange = subresourceRange;
    return *this;
}

/* -- REQUIRED -- */
ImageViewBuilder&
ImageViewBuilder::aspectMask(const VkImageAspectFlags aspectMask) {
    this->_createInfo.subresourceRange.aspectMask = aspectMask;
    this->_requiredOptions.set(OPTION_ASPECT);
    return *this;
}

/* -- REQUIRED -- */
ImageViewBuilder&
ImageViewBuilder::aspect(const VkImageAspectFlagBits aspect_bit) {
    this->_createInfo.subresourceRange.aspectMask |= aspect_bit;
    this->_requiredOptions.set(OPTION_ASPECT);
    return *this;
}

/* -- REQUIRED -- */
ImageViewBuilder& ImageViewBuilder::aspect_color() {
    this->aspect(VK_IMAGE_ASPECT_COLOR_BIT);
    return *this;
}

/* -- REQUIRED -- */
ImageViewBuilder& ImageViewBuilder::aspect_depth() {
    this->aspect(VK_IMAGE_ASPECT_DEPTH_BIT);
    return *this;
}

/* -- REQUIRED -- */
ImageViewBuilder& ImageViewBuilder::aspect_stencil() {
    this->aspect(VK_IMAGE_ASPECT_STENCIL_BIT);
    return *this;
}

ImageViewBuilder& ImageViewBuilder::baseMipLevel(const uint32_t baseMipLevel) {
    this->_createInfo.subresourceRange.baseMipLevel = baseMipLevel;
    return *this;
}

ImageViewBuilder& ImageViewBuilder::levelCount(const uint32_t levelCount) {
    this->_createInfo.subresourceRange.levelCount = levelCount;
    return *this;
}

ImageViewBuilder&
ImageViewBuilder::baseArrayLayer(const uint32_t baseArrayLayer) {
    this->_createInfo.subresourceRange.baseArrayLayer = baseArrayLayer;
    return *this;
}

ImageViewBuilder& ImageViewBuilder::layerCount(const uint32_t layerCount) {
    this->_createInfo.subresourceRange.layerCount = layerCount;
    return *this;
}

} // namespace vxn::vkutils
