/**
 * @file ImageViewBuilder.hpp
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
#include <functional> // for function
#include <memory>     // for shared_ptr
#include <stack>
#include <stdexcept> // for invalid_argument

namespace vxn::vkutils {

class ImageViewBuilder {
  public:
    ImageViewBuilder(const VkDevice device) : _device{device} {
        if (!device) {
            throw std::invalid_argument(
                "Invalid device handle passed to ImageViewBuilder");
        }
    };

    /**
     * Builds the VkImageView object by calling the appropriate driver function.
     * Checks for errors in object creation; throws if one occurs. Will also
     * throw if one of the required options isn't set, and error message will
     * describe which one was missed. If a stack of deletors was provided
     * previously, the appropriate functor will be pushed onto it.
     */
    VkImageView build() const;

    /**
     * Sets an allocator callback to be used for object creation and
     * destruction.
     */
    ImageViewBuilder& allocator(const VkAllocationCallbacks* allocator);

    /**
     * Sets a stack of deletor functors to which an appropriate deletor for this
     * object will be pushed upon calling ImageViewBuilder::build. This class
     * will access the stack through a shared_ptr object.
     */
    ImageViewBuilder&
    deletion_stack(std::shared_ptr<std::stack<std::function<void()>>> deletors);

    /**
     * Helper to match image view to already-allocated image object. Extracts
     * and matches the format. The user still needs to select an aspect to view.
     */
    ImageViewBuilder& allocatedImage(const AllocatedImage image);

    /* Image Create Info ---------------------------------------------------- */

    ImageViewBuilder& pNext(const void* pNext);
    ImageViewBuilder& flags(const VkImageViewCreateFlags flags);
    ImageViewBuilder& flag(const VkImageViewCreateFlagBits flag_bit);

    ImageViewBuilder& image(const VkImage image);
    ImageViewBuilder& viewType(const VkImageViewType viewType);
    ImageViewBuilder& format(const VkFormat format);
    ImageViewBuilder& components(const VkComponentMapping components);

    ImageViewBuilder&
    subresourceRange(const VkImageSubresourceRange subresourceRange);

    ImageViewBuilder& aspectMask(const VkImageAspectFlags aspectMask);
    ImageViewBuilder& aspect(const VkImageAspectFlagBits aspect_bit);
    ImageViewBuilder& aspect_color();
    ImageViewBuilder& aspect_depth();
    ImageViewBuilder& aspect_stencil();

    ImageViewBuilder& baseMipLevel(const uint32_t baseMipLevel);
    ImageViewBuilder& levelCount(const uint32_t levelCount);

    ImageViewBuilder& baseArrayLayer(const uint32_t baseArrayLayer);
    ImageViewBuilder& layerCount(const uint32_t layerCount);

  private:
    /** Logical device to use for creation/deletion of object */
    VkDevice _device = VK_NULL_HANDLE;

    const VkAllocationCallbacks* _allocator = VK_NULL_HANDLE;
    std::shared_ptr<std::stack<std::function<void()>>> _deletors;

    /** Used to track whether the three required options have been set. */
    std::bitset<3> _requiredOptions{false};

    /**
     * Default values for image view creation. Some members are required to be
     * set by the user before calling ImageViewBuilder::build; others have
     * reasonable defaults and are thus optional.
     */
    VkImageViewCreateInfo _createInfo = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
        .pNext = VK_NULL_HANDLE,
        .flags = 0,

        .image = VK_NULL_HANDLE, // required

        // specify how the image should be interpreted
        .viewType = VK_IMAGE_VIEW_TYPE_2D,
        .format = VK_FORMAT_UNDEFINED, // required

        // allows to swizzle the color channels around, or map to constants
        .components =
            {
                .r = VK_COMPONENT_SWIZZLE_IDENTITY,
                .g = VK_COMPONENT_SWIZZLE_IDENTITY,
                .b = VK_COMPONENT_SWIZZLE_IDENTITY,
                .a = VK_COMPONENT_SWIZZLE_IDENTITY,
            },

        // describes the image's purpose and which part to access
        .subresourceRange =
            {
                .aspectMask = VK_IMAGE_ASPECT_NONE, // required

                .baseMipLevel = 0,
                .levelCount = VK_REMAINING_MIP_LEVELS,

                .baseArrayLayer = 0,
                .layerCount = VK_REMAINING_ARRAY_LAYERS,
            },
    };
};

} // namespace vxn::vkutils
