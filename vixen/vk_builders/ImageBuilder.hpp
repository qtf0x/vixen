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
#include <memory> // for shared_ptr

namespace vxn::vkutils {

class ImageBuilder {
  public:
    /** Checks that the allocator is valid. */
    explicit ImageBuilder(const VmaAllocator allocator);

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
    ImageBuilder& flags(VkImageCreateFlags flags);

    ImageBuilder& imageType(VkImageType imageType);
    ImageBuilder& format(VkFormat format);
    ImageBuilder& extent(VkExtent3D extent);
    ImageBuilder& extent(uint32_t width, uint32_t height);
    ImageBuilder& extent(VkExtent2D extent);

    ImageBuilder& mipLevels(uint32_t mipLevels);
    ImageBuilder& arrayLayers(uint32_t arrayLayers);
    ImageBuilder& samples(VkSampleCountFlagBits samples);

    ImageBuilder& tiling(VkImageTiling tiling);

    ImageBuilder& usage(VkImageUsageFlags usage);

    ImageBuilder& exclusive_sharing();
    ImageBuilder& concurrent_sharing();
    ImageBuilder& queueFamilyIndices(std::span<const uint32_t> indices);
    ImageBuilder&
    queueFamilyIndices(std::initializer_list<const uint32_t> indices);

    ImageBuilder& initialLayout(VkImageLayout initialLayout);

  private:
    /** Allocator to use for object creation/deletion. */
    VmaAllocator _allocator = nullptr;
    std::shared_ptr<ObjectManager> _manager = nullptr;

    /** Used to track whether the three required options have been set. */
    std::bitset<2> _requiredOptions{false};

    std::vector<uint32_t> _queueFamilyIndices;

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
