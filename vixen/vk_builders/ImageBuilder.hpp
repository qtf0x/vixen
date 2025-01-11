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

#include <bitset>
#include <functional> // for function
#include <memory>     // for shared_ptr
#include <stack>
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
     * Sets a stack of deletor funtors to which an appropriate deletor for this
     * object will be pushed upon calling ImageBuilder::build. This class
     * will access the stack through a shared_ptr object.
     */
    ImageBuilder&
    deletion_stack(std::shared_ptr<std::stack<std::function<void()>>> deletors);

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

    /* Allocation Create Info ----------------------------------------------- */

    ImageBuilder& alloc_flags(const VmaAllocationCreateFlags flags);
    ImageBuilder& alloc_flag(const VmaAllocationCreateFlagBits flag_bit);

    ImageBuilder& alloc_usage(const VmaMemoryUsage usage);

    ImageBuilder&
    alloc_requiredFlags(const VkMemoryPropertyFlags requiredFlags);
    ImageBuilder&
    alloc_requiredFlag(const VkMemoryPropertyFlagBits requiredFlag_bit);
    ImageBuilder&
    alloc_preferredFlags(const VkMemoryPropertyFlags preferredFlags);
    ImageBuilder&
    alloc_preferredFlag(const VkMemoryPropertyFlagBits preferredFlag_bit);
    ImageBuilder& alloc_memoryTypeBits(const uint32_t memoryTypeBits);
    ImageBuilder& alloc_memoryTypeBit(const uint32_t memoryTypeBit);

    ImageBuilder& alloc_pool(const VmaPool pool);
    ImageBuilder& alloc_pUserData(void* const pUserData);
    ImageBuilder& alloc_priority(const float priority);

  private:
    /** Allocator to use for object creation/deletion. */
    VmaAllocator _allocator = nullptr;
    std::shared_ptr<std::stack<std::function<void()>>> _deletors;

    /** Used to track whether the three required options have been set. */
    std::bitset<2> _requiredOptions{false};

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

    /**
     * Default values for image memory allocation. All values can be left at
     * default if the user knows what they're doing.
     */
    VmaAllocationCreateInfo _allocInfo = {
        .flags = 0,

        // good for many use cases, but needs some special flags to allow
        // mapping (see VMA documentation)
        .usage = VMA_MEMORY_USAGE_AUTO,

        // these three are Vulkan enums
        .requiredFlags = 0,
        .preferredFlags = 0,
        .memoryTypeBits = 0,

        .pool = nullptr,
        .pUserData = nullptr,
        .priority = 0.f,
    };
};

} // namespace vxn::vkutils
