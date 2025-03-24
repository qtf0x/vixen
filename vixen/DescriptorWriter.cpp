/**
 * @file DescriptorWriter.cpp
 * @author Vincent Marias <qtf0x@pm.me>
 * @brief Part of the VixEn rendering engine.
 *
 * @desc See DescriptorWriter.hpp.
 * @copyright (c) 2025 Vincent Marias. All rights reserved.
 */

#include "DescriptorWriter.hpp"

namespace vxn::vkutils {

void DescriptorWriter::write_image(const uint32_t binding,
                                   VkImageView const imageView,
                                   VkSampler const sampler,
                                   const VkImageLayout layout,
                                   const VkDescriptorType type) {
    // info struct describes which image + sampler we're binding
    const auto& info = this->_imageInfos.emplace_back(VkDescriptorImageInfo{
        // some of these parameters are optional depending on which descriptor
        // type is being bound
        .sampler = sampler,
        .imageView = imageView,
        .imageLayout = layout,
    });

    // write struct describes where to bind the descriptor, and optionally how
    // to bind multiple in an array
    this->_writes.push_back(VkWriteDescriptorSet{
        .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,

        .dstSet = VK_NULL_HANDLE, // left empty until we need to write it
        .dstBinding = binding,

        .descriptorCount = 1,
        .descriptorType = type,

        .pImageInfo = &info,
    });
}

void DescriptorWriter::write_buffer(const uint32_t binding,
                                    VkBuffer const buffer,
                                    const VkDeviceSize size,
                                    const VkDeviceSize offset,
                                    const VkDescriptorType type) {
    // info struct describes which part of which buffer we're binding
    const auto& info = this->_bufferInfos.emplace_back(VkDescriptorBufferInfo{
        .buffer = buffer,
        .offset = offset,
        .range = size,
    });

    // write struct describes where to bind the descriptor, and optionally how
    // to bind multiple in an array
    this->_writes.push_back(VkWriteDescriptorSet{
        .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,

        .dstSet = VK_NULL_HANDLE, // left empty until we need to write it
        .dstBinding = binding,

        .descriptorCount = 1,
        .descriptorType = type,

        .pBufferInfo = &info,
    });
}
void DescriptorWriter::clear() {
    this->_imageInfos.clear();
    this->_bufferInfos.clear();
    this->_writes.clear();
}
void DescriptorWriter::update_set(VkDevice const device,
                                  VkDescriptorSet const set) {
    for (auto& write : this->_writes) {
        write.dstSet = set;
    }

    vkUpdateDescriptorSets(device, static_cast<uint32_t>(this->_writes.size()),
                           this->_writes.data(), 0, nullptr);
}

} // namespace vxn::vkutils
