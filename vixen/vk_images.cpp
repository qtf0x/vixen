#include "vk_images.hpp"

#include <stdexcept> // for invalid_argument

namespace vxn::vkutils {

bool has_stencil_component(const VkFormat format) {
    return format == VK_FORMAT_D32_SFLOAT_S8_UINT ||
           format == VK_FORMAT_D24_UNORM_S8_UINT;
}

void transition_image_layout(const VkCommandBuffer commandBuffer,
                             const VkImage image, const VkFormat format,
                             const VkImageLayout oldLayout,
                             const VkImageLayout newLayout,
                             const uint32_t mipLevels /*= 1*/) {
    VkImageMemoryBarrier2 barrier{};
    barrier = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,

        // stage and access masks chosen below

        .oldLayout = oldLayout,
        .newLayout = newLayout,

        .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,

        .image = image,

        .subresourceRange =
            {
                // aspect mask chosen below
                .baseMipLevel = 0,
                .levelCount = mipLevels,
                .baseArrayLayer = 0,
                .layerCount = VK_REMAINING_ARRAY_LAYERS, // who cares?
            },
    };

    // choose correct subresource aspect based on the new layout
    if (newLayout == VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL) {
        barrier.subresourceRange.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT;

        if (vxn::vkutils::has_stencil_component(format)) {
            barrier.subresourceRange.aspectMask |= VK_IMAGE_ASPECT_STENCIL_BIT;
        }
    } else {
        barrier.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    }

    /* -- Determine Access Masks and Pipeline Stages Based on Layouts -- */

    if (oldLayout == VK_IMAGE_LAYOUT_UNDEFINED &&
        newLayout == VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL) {
        // transfer writes that don't need to wait on anything
        barrier.srcStageMask = VK_PIPELINE_STAGE_2_TOP_OF_PIPE_BIT;
        barrier.srcAccessMask = VK_ACCESS_2_NONE;

        barrier.dstStageMask = VK_PIPELINE_STAGE_2_TRANSFER_BIT;
        barrier.dstAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT;
    } else if (oldLayout == VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL &&
               newLayout == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL) {
        // shader reads should wait on transfer writes
        barrier.srcStageMask = VK_PIPELINE_STAGE_2_TRANSFER_BIT;
        barrier.srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT;

        barrier.dstStageMask = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
        barrier.dstAccessMask = VK_ACCESS_2_SHADER_READ_BIT;
    } else if (oldLayout == VK_IMAGE_LAYOUT_UNDEFINED &&
               newLayout == VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL) {
        // depth read/write doesn't need to wait on anything
        barrier.srcStageMask = VK_PIPELINE_STAGE_2_TOP_OF_PIPE_BIT;
        barrier.srcAccessMask = VK_ACCESS_2_NONE;

        barrier.dstStageMask = VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT;
        barrier.dstAccessMask = VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT |
                                VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
    } else if (oldLayout == VK_IMAGE_LAYOUT_UNDEFINED &&
               newLayout == VK_IMAGE_LAYOUT_GENERAL) {
        // color read/write doesn't need to wait on anything
        barrier.srcStageMask = VK_PIPELINE_STAGE_2_TOP_OF_PIPE_BIT;
        barrier.srcAccessMask = VK_ACCESS_2_NONE;

        barrier.dstStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
        barrier.dstAccessMask = VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT |
                                VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT;
    } else if (oldLayout == VK_IMAGE_LAYOUT_GENERAL &&
               newLayout == VK_IMAGE_LAYOUT_PRESENT_SRC_KHR) {
        // presentation should wait on color output
        barrier.srcStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
        barrier.srcAccessMask = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT;

        barrier.dstStageMask = VK_PIPELINE_STAGE_2_BOTTOM_OF_PIPE_BIT;
        barrier.dstAccessMask = VK_ACCESS_2_NONE;
    } else {
        throw std::invalid_argument("unsupported layout transition!");
    }

    /* -- Wrap Pipeline in Dependency, Record to Buffer -- */

    VkDependencyInfo depInfo{};
    depInfo = {
        .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,

        .imageMemoryBarrierCount = 1,
        .pImageMemoryBarriers = &barrier,
    };

    vkCmdPipelineBarrier2(commandBuffer, &depInfo);
}

// void create_image(const VkExtent3D extent, const uint32_t mipLevels,
//                   const VkSampleCountFlagBits numSamples, const VkFormat
//                   format, const VkImageTiling tiling, const VkImageUsageFlags
//                   imageUsage, const VkSharingMode sharingMode, const
//                   std::vector<uint32_t> queueFamilyIndices,
//                   vxn::vkutils::AllocatedImage& imageObj,
//                   const VmaAllocator allocator,
//                   const VmaMemoryUsage memoryUsage,
//                   const VkMemoryPropertyFlags memoryProperties) {
//     imageObj.extent = extent;
//     imageObj.format = format;
//
//     VkImageCreateInfo imageInfo{};
//     imageInfo = {
//         .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
//         .flags = 0, // optional
//
//         // coordinate system for addressing texels
//         .imageType = VK_IMAGE_TYPE_2D,
//         .format = format,
//         .extent = extent,
//
//         // not using array textures
//         .mipLevels = mipLevels,
//         .arrayLayers = 1,
//         .samples = numSamples,
//
//         // only need to access texels from shader(s)
//         .tiling = tiling,
//
//         // used as transfer destination, sampler source, etc.
//         .usage = imageUsage,
//
//         .sharingMode = sharingMode,
//         .queueFamilyIndexCount =
//             static_cast<uint32_t>(queueFamilyIndices.size()),
//         .pQueueFamilyIndices = queueFamilyIndices.data(),
//
//         // first transition discards texels
//         .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
//     };
//
//     VmaAllocationCreateInfo allocInfo{};
//     allocInfo = {
//         .usage = memoryUsage,
//         .requiredFlags = memoryProperties,
//     };
//
//     // allocate and create the image
//     vmaCreateImage(allocator, &imageInfo, &allocInfo, &imageObj.image,
//                    &imageObj.allocation, nullptr);
//
//     // if (vkCreateImage(this->logicalDevice, &imageInfo, nullptr, &image) !=
//     //     VK_SUCCESS) {
//     //     throw std::runtime_error("failed to create image!");
//     // }
//
//     // query memory requirements for texture image
//     // VkMemoryRequirements memRequirements;
//     // vkGetImageMemoryRequirements(this->logicalDevice, image,
//     // &memRequirements);
//
//     // VkMemoryAllocateInfo allocInfo{};
//     // allocInfo = {
//     //     .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
//
//     //    .allocationSize = memRequirements.size,
//     //    .memoryTypeIndex =
//     //        this->findMemoryType(memRequirements.memoryTypeBits,
//     properties),
//     //};
//
//     // if (vkAllocateMemory(this->logicalDevice, &allocInfo, nullptr,
//     //                      &imageMemory) != VK_SUCCESS) {
//     //     throw std::runtime_error("failed to allocate image memory!");
//     // }
//
//     // bind texture image to device-local memory
//     // vkBindImageMemory(this->logicalDevice, image, imageMemory, 0);
// }

} // namespace vxn::vkutils
