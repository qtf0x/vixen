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
#include "AllocatedObject.tpp"
#include "ObjectManager.hpp"

namespace vxn::vkutils {

class ImageBuilder final : public AllocatedObject<ImageBuilder> {
  public:
    /** Checks that the allocator is valid. */
    explicit ImageBuilder(VmaAllocator allocator);

    /**
     * Builds the VkImage object by calling the appropriate VMA function.
     * Checks for errors in object creation; throws if one occurs. Will also
     * throw if one of the required options isn't set, and error message will
     * describe which one was missed. If a stack of deletors was provided
     * previously, the appropriate functor will be pushed onto it.
     */
    AllocatedImage build() const;

    /* Miscellany ----------------------------------------------------------- */

    /**
     * This object's lifetime will be managed by the specified object manager
     * (i.e., destruction will occur when the manager gets flushed).
     */
    ImageBuilder& managed_by(ObjectManager& manager);

    ImageBuilder& _return_this() override;

    /* Create Info ---------------------------------------------------------- */

    ImageBuilder& pNext(const void* pNext);
    ImageBuilder& flags(VkImageCreateFlags flags);

    ImageBuilder& type(VkImageType type);
    ImageBuilder& format(VkFormat format);
    ImageBuilder& extent(VkExtent3D extent);
    ImageBuilder& extent(uint32_t width, uint32_t height);
    ImageBuilder& extent(VkExtent2D extent);

    ImageBuilder& mipLevels(uint32_t mipLevels);
    ImageBuilder& arrayLayers(uint32_t arrayLayers);
    ImageBuilder& samples(VkSampleCountFlagBits samples);

    ImageBuilder& tiling(VkImageTiling tiling);

    ImageBuilder& usage(VkImageUsageFlags usage);

    ImageBuilder&
    share_concurrent(std::span<const uint32_t> queueFamilyIndices);
    ImageBuilder&
    share_concurrent(std::initializer_list<const uint32_t> queueFamilyIndices);

    ImageBuilder& initialLayout(VkImageLayout initialLayout);

  private:
    /** Manages object lifetime (deletes it). */
    ObjectManager* _manager = nullptr;

    /** Queue families that will access image in concurrent sharing mode. */
    std::vector<uint32_t> _queueFamilyIndices;

    /**
     * Default values for image creation. Some members are required to be
     * set by the user before calling ImageBuilder::build; others have
     * reasonable defaults and are thus optional.
     */
    VkImageCreateInfo _createInfo = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
        .pNext = nullptr,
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
        .pQueueFamilyIndices = nullptr,

        .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
    };
};

} // namespace vxn::vkutils
