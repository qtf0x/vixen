/**
 * @file BufferBuilder.hpp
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

class BufferBuilder final : public AllocatedObject<BufferBuilder> {
  public:
    explicit BufferBuilder(VmaAllocator allocator);

    /**
     * Builds the VkBuffer object by calling the appropriate VMA function.
     * Checks for errors in object creation; throws if one occurs. Will also
     * throw if one of the required options isn't set, and error message will
     * describe which one was missed. If a stack of deletors was provided
     * previously, the appropriate functor will be pushed onto it.
     */
    AllocatedBuffer build() const;

    /* Miscellany ----------------------------------------------------------- */

    /**
     * This object's lifetime will be managed by the specified object manager
     * (i.e., destruction will occur when the manager gets flushed).
     */
    BufferBuilder& managed_by(ObjectManager& manager);

    BufferBuilder& _return_this() override;

    /* Create Info ---------------------------------------------------------- */

    BufferBuilder& pNext(const void* pNext);
    BufferBuilder& flags(VkBufferCreateFlags flags);

    BufferBuilder& size(VkDeviceSize size);
    BufferBuilder& usage(VkBufferUsageFlags usage);

    BufferBuilder&
    share_concurrent(std::span<const uint32_t> queueFamilyIndices);
    BufferBuilder&
    share_concurrent(std::initializer_list<const uint32_t> queueFamilyIndices);

  private:
    /** Manages object lifetime (deletes it). */
    ObjectManager* _manager = nullptr;

    /** Queue families that will access buffer in concurrent sharing mode. */
    std::vector<uint32_t> _queueFamilyIndices;

    /**
     * Default values for buffer creation. Some members are required to be
     * set by the user before calling BufferBuilder::build; others have
     * reasonable defaults and are thus optional.
     */
    VkBufferCreateInfo _createInfo = {
        .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
        .pNext = nullptr,
        .flags = 0,

        .size = 0,  // required
        .usage = 0, // required

        .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
        .queueFamilyIndexCount = 0,
        .pQueueFamilyIndices = nullptr,
    };
};

} // namespace vxn::vkutils
