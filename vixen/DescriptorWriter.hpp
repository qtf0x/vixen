/**
 * @file DescriptorWriter.hpp
 * @author Vincent Marias <qtf0x@pm.me>
 * @brief Part of the VixEn rendering engine.
 *
 * @desc Handles writing bindings to descriptor sets. Can be set-up and reused,
 * or cleared and set up again for every update.
 * @copyright (c) 2025 Vincent Marias. All rights reserved.
 */

#pragma once

#include "vk_types.hpp" // for Vulkan header

#include <deque>
#include <vector>

#include <cstdint> // for uint32_t

namespace vxn::vkutils {

class DescriptorWriter {
  public:
    /**
     * @param[in] binding Where to bind image descriptor in the set
     * @param[in] imageView Which image to bind (optional)
     * @param[in] sampler Which sampler to bind (optional)
     * @param[in] layout Layout of imageView (optional)
     * @param[in] type Image descriptor type (determines optional params)
     *
     * @brief Adds an image descriptor binding that will be used on the next
     * call to DescriptorWriter::update_set.
     */
    void write_image(uint32_t binding, VkImageView imageView, VkSampler sampler,
                     VkImageLayout layout, VkDescriptorType type);

    /**
     * @param[in] binding Where to bind image descriptor in the set
     * @param[in] buffer Which buffer to bind
     * @param[in] size Size of bound region
     * @param[in] offset Offset into buffer to start of bound region
     * @param[in] type Buffer descriptor type
     *
     * @brief Adds a buffer descriptor binding that will be used on the next
     * call to DescriptorWriter::update_set.
     */
    void write_buffer(uint32_t binding, VkBuffer buffer, VkDeviceSize size,
                      VkDeviceSize offset, VkDescriptorType type);

    /**
     * @brief Clears all previously added descriptor binding writes.
     */
    void clear();

    /**
     * @param device Need the device for driver call
     * @param set Descriptor set to be updated with new bindings
     *
     * @brief Updates a given descriptor set with all previously added binding
     * writes.
     */
    void update_set(VkDevice device, VkDescriptorSet set);

  private:
    // std::deque is guaranteed to keep pointers to elements valid
    // and the writes hold pointers to the info structs, so...
    std::deque<VkDescriptorImageInfo> _imageInfos;
    std::deque<VkDescriptorBufferInfo> _bufferInfos;
    std::vector<VkWriteDescriptorSet> _writes;
};

} // namespace vxn::vkutils
