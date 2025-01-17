/**
 * @file ImageBuilder.hpp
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

class ImageBuilder {
  public:
    ImageBuilder(const VmaAllocator allocator) : _allocator{allocator} {
        if (!allocator) {
            throw std::invalid_argument(
                "Invalid allocator passed to ImageBuilder");
        }
    };

    /**
     * Builds the VkImage object by calling the appropriate VMA function.
     * Checks for errors in object creation; throws if one occurs. Will also
     * throw if one of the required options isn't set, and error message will
     * describe which one was missed. If a stack of deletors was provided
     * previously, the appropriate functor will be pushed onto it.
     */
    AllocatedImage build() const;

    /**
     * This object's lifetime will be managed by the specified object manager
     * (i.e., destruction will occur when the manager gets flushed).
     */
    ImageBuilder& managed_by(const std::shared_ptr<ObjectManager> manager);

    /**
     * Use this if you need custom allocation flags.
     */
    ImageBuilder& allocationInfo(const VmaAllocationCreateInfo allocInfo);

    /* Image Create Info ---------------------------------------------------- */

    ImageBuilder& pNext(const void* pNext);
    ImageBuilder& flags(const VkImageCreateFlags flags);
    ImageBuilder& flag(const VkImageCreateFlagBits flag_bit);

    ImageBuilder& imageType(const VkImageType imageType);
    ImageBuilder& format(const VkFormat format);
    ImageBuilder& extent(const VkExtent3D extent);
    ImageBuilder& extent(const uint32_t width, const uint32_t height);
    ImageBuilder& extent(const VkExtent2D extent);

    ImageBuilder& mipLevels(const uint32_t mipLevels);
    ImageBuilder& arrayLayers(const uint32_t arrayLayers);
    ImageBuilder& samples(const VkSampleCountFlagBits samples);

    ImageBuilder& tiling(const VkImageTiling tiling);

    ImageBuilder& usage(const VkImageUsageFlags usage);
    ImageBuilder& usage(const VkImageUsageFlagBits usage_bit);

    ImageBuilder& sharingMode(const VkSharingMode sharingMode);
    ImageBuilder& sharingMode_exclusive();
    ImageBuilder& sharingMode_concurrent();
    ImageBuilder& queueFamilyIndexCount(const uint32_t queueFamilyIndexCount);
    ImageBuilder&
    pQueueFamilyIndices(const uint32_t* const pQueueFamilyIndices);
    ImageBuilder&
    queueFamilyIndices(const std::vector<uint32_t>& queueFamilyIndices);

    ImageBuilder& initialLayout(const VkImageLayout initialLayout);

  private:
    /** Allocator to use for object creation/deletion. */
    VmaAllocator _allocator = nullptr;
    std::shared_ptr<ObjectManager> _manager = nullptr;

    /** Used to track whether the three required options have been set. */
    std::bitset<2> _requiredOptions{false};

    VmaAllocationCreateInfo _allocInfo = {
        .usage = VMA_MEMORY_USAGE_AUTO,
        .pool = VK_NULL_HANDLE,
    };

    /**
     * Default values for image creation. Some members are required to be
     * set by the user before calling ImageBuilder::build; others have
     * reasonable defaults and are thus optional.
     */
    VkImageCreateInfo _createInfo = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
        .pNext = VK_NULL_HANDLE,
        .flags = 0,

        // coordinate system for addressing texels
        .imageType = VK_IMAGE_TYPE_2D,
        .format = VK_FORMAT_UNDEFINED, // required
        .extent =
            {
                .width = 0,  // required
                .height = 0, // required
                .depth = 1,
            },

        // mip-mapping and array textures
        .mipLevels = 1,
        .arrayLayers = 1,
        .samples = VK_SAMPLE_COUNT_1_BIT,

        // linear tiling only useful for CPU read-back anyway
        .tiling = VK_IMAGE_TILING_OPTIMAL,

        // used as transfer destination, sampler source, etc.
        .usage = 0,

        .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
        .queueFamilyIndexCount = 0,
        .pQueueFamilyIndices = VK_NULL_HANDLE,

        .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
    };
};

} // namespace vxn::vkutils
