#pragma once

#include "vk_types.hpp"

namespace vxn::vkutils {

bool has_stencil_component(const VkFormat format);

void transition_image_layout(const VkCommandBuffer commandBuffer,
                             const VkImage image, const VkFormat format,
                             const VkImageLayout oldLayout,
                             const VkImageLayout newLayout,
                             const uint32_t mipLevels = 1);

/**
 * Helper function to create an image object backed by device memory.
 */
// void create_image(const VkExtent3D extent, const uint32_t mipLevels,
//                   const VkSampleCountFlagBits numSamples, const VkFormat
//                   format, const VkImageTiling tiling, const VkImageUsageFlags
//                   imageUsage, const VkSharingMode sharingMode, const
//                   std::vector<uint32_t> queueFamilyIndices,
//                   vxn::vkutils::AllocatedImage& imageObj,
//                   const VmaAllocator allocator,
//                   const VmaMemoryUsage memoryUsage,
//                   const VkMemoryPropertyFlags memoryProperties);

} // namespace vxn::vkutils
