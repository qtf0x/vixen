#include "vk_images.hpp"

#include <stdexcept> // for invalid_argument

namespace vxn::vkutils {

std::vector<VkSampleCountFlagBits>
getRenderAvailSampleCounts(const VkPhysicalDeviceProperties& props) {
    const VkSampleCountFlags counts =
        props.limits.framebufferColorSampleCounts &
        props.limits.framebufferDepthSampleCounts;

    const auto available = [counts](const VkSampleCountFlagBits count) {
        return count & counts;
    };
    return POSSIBLE_SAMPLE_COUNTS | std::views::filter(available) |
           std::ranges::to<std::vector>();
}

std::string sampleCountStr(const VkSampleCountFlagBits cnt) {
    return std::to_string(SAMPLE_COUNT_INTS.at(cnt)) + "x" +
           (cnt == VK_SAMPLE_COUNT_1_BIT ? " (none)" : "");
}

bool has_stencil_component(const VkFormat format) {
    return format == VK_FORMAT_D32_SFLOAT_S8_UINT ||
           format == VK_FORMAT_D24_UNORM_S8_UINT;
}

void transition_image_layout(
    const VkCommandBuffer commandBuffer, const VkImage image,
    const VkFormat format, const VkImageLayout oldLayout,
    const VkImageLayout newLayout,
    const uint32_t mipLevels /*= VK_REMAINING_MIP_LEVELS*/) {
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
    if (newLayout == VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL ||
        newLayout == VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL) {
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
    } else if (oldLayout == VK_IMAGE_LAYOUT_GENERAL &&
               newLayout == VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL) {
        // going to be used as transfer dest, wait on all writes
        barrier.srcStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
        barrier.srcAccessMask =
            VK_ACCESS_2_SHADER_WRITE_BIT | VK_ACCESS_2_TRANSFER_WRITE_BIT;

        barrier.dstStageMask = VK_PIPELINE_STAGE_2_TRANSFER_BIT;
        barrier.dstAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT;
    } else if ((oldLayout == VK_IMAGE_LAYOUT_GENERAL ||
                oldLayout == VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL) &&
               newLayout == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL) {
        // shader reads should wait on any operations
        barrier.srcStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
        barrier.srcAccessMask = VK_ACCESS_2_SHADER_WRITE_BIT;

        barrier.dstStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
        barrier.dstAccessMask = VK_ACCESS_2_SHADER_READ_BIT;
    } else if (oldLayout == VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL &&
               newLayout == VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL) {
        // attachment accesses should wait on transfer writes
        barrier.srcStageMask = VK_PIPELINE_STAGE_2_TRANSFER_BIT;
        barrier.srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT;

        barrier.dstStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
        barrier.dstAccessMask = VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT |
                                VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT;
    } else if (oldLayout == VK_IMAGE_LAYOUT_UNDEFINED &&
               newLayout == VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL) {
        // attachment accesses should wait on all writes
        barrier.srcStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
        barrier.srcAccessMask =
            VK_ACCESS_2_TRANSFER_WRITE_BIT | VK_ACCESS_2_SHADER_WRITE_BIT;

        barrier.dstStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
        barrier.dstAccessMask = VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT |
                                VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT;
    } else if (oldLayout == VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL &&
               newLayout == VK_IMAGE_LAYOUT_PRESENT_SRC_KHR) {
        // presentation should wait on transfer writes
        barrier.srcStageMask = VK_PIPELINE_STAGE_2_TRANSFER_BIT;
        barrier.srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT;

        barrier.dstStageMask = VK_PIPELINE_STAGE_2_BOTTOM_OF_PIPE_BIT;
        barrier.dstAccessMask = VK_ACCESS_2_NONE;
    } else if (oldLayout == VK_IMAGE_LAYOUT_UNDEFINED &&
               (newLayout == VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL ||
                newLayout == VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL)) {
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
    } else if ((oldLayout == VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL ||
                oldLayout == VK_IMAGE_LAYOUT_GENERAL) &&
               newLayout == VK_IMAGE_LAYOUT_PRESENT_SRC_KHR) {
        // presentation should wait on color output
        barrier.srcStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
        barrier.srcAccessMask = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT;

        barrier.dstStageMask = VK_PIPELINE_STAGE_2_BOTTOM_OF_PIPE_BIT;
        barrier.dstAccessMask = VK_ACCESS_2_NONE;
    } else if ((oldLayout == VK_IMAGE_LAYOUT_GENERAL ||
                oldLayout == VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL) &&
               newLayout == VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL) {
        // transfer reads should wait on color writes
        barrier.srcStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
        barrier.srcAccessMask = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT;

        barrier.dstStageMask = VK_PIPELINE_STAGE_2_TRANSFER_BIT;
        barrier.dstAccessMask = VK_ACCESS_2_TRANSFER_READ_BIT;
    } else if (oldLayout == VK_IMAGE_LAYOUT_GENERAL &&
               newLayout == VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL) {
        // color read/write should wait on last one
        barrier.srcStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
        barrier.srcAccessMask = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT;

        barrier.dstStageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
        barrier.dstAccessMask = VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT |
                                VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT;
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

void copy_image_to_image(const VkCommandBuffer cmdBuffer,
                         const VkImage srcImage, const VkExtent2D srcExtent,
                         const VkImage dstImage, const VkExtent2D dstExtent,
                         const uint32_t srcMipLevel /*= 0*/,
                         const uint32_t dstMipLevel /*= 0*/) {
    // define copy regions
    VkImageBlit2 blitRegion{};
    blitRegion = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_BLIT_2,
        .pNext = VK_NULL_HANDLE,

        /* -- Source Region (whole image) -- */
        .srcSubresource =
            {
                .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                .mipLevel = srcMipLevel,
                .baseArrayLayer = 0,
                .layerCount = 1, // would use REMAINING if the feature worked
            },
        .srcOffsets =
            {
                {0, 0, 0},
                {static_cast<int32_t>(srcExtent.width),
                 static_cast<int32_t>(srcExtent.height), 1},
            },

        /* -- Destination Region (whole image) -- */
        .dstSubresource =
            {
                .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                .mipLevel = dstMipLevel,
                .baseArrayLayer = 0,
                .layerCount = 1,
            },
        .dstOffsets =
            {
                {0, 0, 0},
                {static_cast<int32_t>(dstExtent.width),
                 static_cast<int32_t>(dstExtent.height), 1},
            },
    };

    // command parameters for the blit
    VkBlitImageInfo2 blitInfo{};
    blitInfo = {
        .sType = VK_STRUCTURE_TYPE_BLIT_IMAGE_INFO_2,
        .pNext = VK_NULL_HANDLE,

        // assuming images are already in correct layouts for transfer op
        .srcImage = srcImage,
        .srcImageLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,

        .dstImage = dstImage,
        .dstImageLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,

        .regionCount = 1,
        .pRegions = &blitRegion,
        .filter = VK_FILTER_LINEAR,
    };

    // record the blit command!
    vkCmdBlitImage2(cmdBuffer, &blitInfo);

    // TODO: Use VkCmdCopyImage for better performance if the extents match.
}

void copy_buffer_to_image(VkCommandBuffer const cmdBuffer,
                          VkBuffer const buffer, VkImage const image,
                          const VkExtent3D imgExtent) {
    // defines which part of the buffer is copied to which part of the image
    const VkBufferImageCopy region = {
        .bufferOffset = 0,

        // for tightly packed pixels, specify 0 for both
        .bufferRowLength = 0,
        .bufferImageHeight = 0,

        // to which part of the image will pixels be copied
        .imageSubresource =
            {
                .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                .mipLevel = 0,
                .baseArrayLayer = 0,
                .layerCount = 1,
            },
        .imageOffset = {0, 0, 0},
        .imageExtent = imgExtent,
    };

    vkCmdCopyBufferToImage(cmdBuffer, buffer, image,
                           VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);
}

auto calc_mip_levels(const VkExtent2D dimensions) -> std::uint32_t {
    return static_cast<uint32_t>(std::floor(
               std::log2(std::max(dimensions.width, dimensions.height)))) +
           1;
}

void generate_mip_maps(VkCommandBuffer const commandBuffer,
                       const AllocatedImage image) {
    // check if image format supports linear blitting
    // VkFormatProperties formatProperties;
    // vkGetPhysicalDeviceFormatProperties(this->_physicalDevice, this->_format,
    //                                     &formatProperties);
    //
    // if (!(formatProperties.optimalTilingFeatures &
    //       VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT)) {
    //     throw std::runtime_error(
    //         "texture format does not support linear blitting!");
    // }

    // vkCmdBlitImage is considered a transfer operation, but must be submitted
    // to a queue with graphics capability
    // this->_immSubmit(
    //     CommandType::GRAPHICS_CMD,
    //     [extent = this->_textureExtent, mipLevels = this->_mipLevels,
    //      texture](VkCommandBuffer const cmdBuffer) {
    /* -- Set Up Image Memory Barrier for Transitions -- */

    // we'll reuse this barrier (and most of its initial values) for
    // each transition
    VkImageMemoryBarrier2 barrier = {
        .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,

        // stage and access masks vary by mip level (see below)

        .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,

        .image = image.image,
        .subresourceRange =
            {
                .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,

                // base mip level varies in loop below
                .levelCount = 1,

                .baseArrayLayer = 0,
                .layerCount = VK_REMAINING_ARRAY_LAYERS,
            },
    };

    VkDependencyInfo depInfo = {
        .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,

        .imageMemoryBarrierCount = 1,
        .pImageMemoryBarriers = &barrier,
    };

    /* -- Begin Recording -- */

    int32_t mipWidth = static_cast<int32_t>(image.extent.width),
            mipHeight = static_cast<int32_t>(image.extent.height);

    // barrier.srcStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
    // barrier.srcAccessMask =
    //     VK_ACCESS_2_TRANSFER_WRITE_BIT | VK_ACCESS_2_SHADER_WRITE_BIT;
    //
    // barrier.dstStageMask = VK_PIPELINE_STAGE_2_TRANSFER_BIT;
    // barrier.dstAccessMask = VK_ACCESS_2_TRANSFER_READ_BIT;
    //
    // barrier.oldLayout = VK_IMAGE_LAYOUT_GENERAL;
    // barrier.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    //
    // barrier.subresourceRange.baseMipLevel = 0;
    // barrier.subresourceRange.levelCount = 6;
    //
    // vkCmdPipelineBarrier2(commandBuffer, &depInfo);

    for (uint32_t i = 1; i < image.mipLevels; ++i) {
        /* -- Transition Previous Level to Transfer Source -- */

        // wait for transfer writes to finish (either from initial
        // buffer-to-image copy or from previous blit command)
        barrier.srcStageMask = VK_PIPELINE_STAGE_2_TRANSFER_BIT;
        barrier.srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT;

        barrier.dstStageMask = VK_PIPELINE_STAGE_2_TRANSFER_BIT;
        barrier.dstAccessMask = VK_ACCESS_2_TRANSFER_READ_BIT;

        barrier.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        barrier.newLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;

        barrier.subresourceRange.baseMipLevel = i - 1;
        barrier.subresourceRange.levelCount = 1;

        vkCmdPipelineBarrier2(commandBuffer, &depInfo);

        /* --  Blit From Previous Level to Current -- */

        VkImageBlit blit = {
            .srcSubresource =
                {
                    .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                    .mipLevel = i - 1,
                    .baseArrayLayer = 0,
                    .layerCount = 6,
                },
            .srcOffsets =
                {
                    // note the Z-coordinate going from 0 to 1
                    // (2D images have a depth of 1)
                    {0, 0, 0},
                    {mipWidth, mipHeight, 1},
                },

            .dstSubresource =
                {
                    .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                    .mipLevel = i,
                    .baseArrayLayer = 0,
                    .layerCount = 6,
                },
            .dstOffsets =
                {
                    {0, 0, 0},
                    // each mip level half the size of previous, avoid 0
                    // dimensions
                    {std::max(mipWidth / 2, 1), std::max(mipHeight / 2, 1), 1},
                },
        };

        vkCmdBlitImage(commandBuffer, image.image,
                       VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, image.image,
                       VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &blit,
                       VK_FILTER_LINEAR);

        /* -- Transition Previous Level to Shader Source -- */

        // wait on transfer reads
        barrier.srcStageMask = VK_PIPELINE_STAGE_2_TRANSFER_BIT;
        barrier.srcAccessMask = VK_ACCESS_2_TRANSFER_READ_BIT;

        barrier.dstStageMask = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
        barrier.dstAccessMask = VK_ACCESS_2_SHADER_READ_BIT;

        barrier.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
        barrier.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

        barrier.subresourceRange.baseMipLevel = i - 1;

        vkCmdPipelineBarrier2(commandBuffer, &depInfo);

        // halve the next mip level size
        // Note: For non-square images, once the smaller dimension reaches 1, it
        // should remain there for all remaining mip levels.
        mipWidth = std::max(mipWidth / 2, 1);
        mipHeight = std::max(mipHeight / 2, 1);
    }

    /* -- Transition Very Last Level to Shader Source -- */

    // wait on transfer writes
    barrier.srcStageMask = VK_PIPELINE_STAGE_2_TRANSFER_BIT;
    barrier.srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT;

    barrier.dstStageMask = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
    barrier.dstAccessMask = VK_ACCESS_2_SHADER_READ_BIT;

    barrier.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    barrier.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

    barrier.subresourceRange.baseMipLevel = image.mipLevels - 1;

    vkCmdPipelineBarrier2(commandBuffer, &depInfo);
    // });
}

} // namespace vxn::vkutils
