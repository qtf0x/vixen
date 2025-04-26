/**
 * @file TextureBuilder.cpp
 * @author Vincent Marias <qtf0x@pm.me>
 * @brief Part of the VixEn rendering engine.
 *
 * @desc
 * @copyright (c) 2025 Vincent Marias. All rights reserved.
 */

#include "TextureBuilder.hpp"

#include "../vk_images.hpp"
#include "BufferBuilder.hpp"
#include "ImageBuilder.hpp"
#include "ImageViewBuilder.hpp"

#include <stb/stb_image.h>

#include <algorithm> // for max
#include <print>
#include <stdexcept> // for invalid_argument

#include <cmath>   // for floor, log2
#include <cstring> // for memcpy
#include <iostream>

namespace vxn::vkutils {

enum class TextureBuilder::TextureSource : uint32_t {
    NONE = 0,
    FILE,
    BUFFER,
    COLOR,
    CHECKERBOARD
};

TextureBuilder::TextureBuilder(
    VkDevice const device, VkPhysicalDevice const physicalDevice,
    VmaAllocator const allocator,
    std::function<void(CommandType, std::function<void(VkCommandBuffer)>&&)>&&
        immSubmit,
    const QueueFamilyIndices& queueFamilies)
    : _device(device), _physicalDevice(physicalDevice), _allocator(allocator),
      _immSubmit(immSubmit), _queueFamilies(queueFamilies),
      _source(TextureSource::NONE) {}

bool TextureBuilder::hasSource() const {
    return this->_source != TextureSource::NONE;
}

AllocatedImage TextureBuilder::build() {
    // load pixel data into staging buffer
    switch (this->_source) {
    case TextureSource::FILE:
        this->_load_from_file();
        break;
    case TextureSource::BUFFER:
        this->_load_from_buffer();
        break;
    case TextureSource::COLOR:
        this->_load_solid_color();
        break;
    case TextureSource::CHECKERBOARD:
        this->_generate_checkerboard();
        break;
    case TextureSource::NONE:
    default:
        throw std::invalid_argument("Texture source not specified!");
    }

    // now that we know the extent, can calculate mip levels
    // Note: +1 so that original image has a mip level.
    if (this->_mipMapped) {
        this->_mipLevels =
            static_cast<uint32_t>(std::floor(std::log2(std::max(
                this->_textureExtent.width, this->_textureExtent.height)))) +
            1;
    }

    // create image object backed by device-local memory
    auto texture =
        ImageBuilder(this->_allocator)
            .extent(this->_textureExtent)
            .format(this->_format)
            .mipLevels(this->_mipLevels)
            .usage(VK_IMAGE_USAGE_TRANSFER_SRC_BIT |
                   VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT)
            .share_concurrent({this->_queueFamilies.graphicsFamily.value(),
                               this->_queueFamilies.transferFamily.value()})
            .memory_usage(VMA_MEMORY_USAGE_GPU_ONLY)
            .managed_by(*this->_manager)
            .build();

    texture.imageView = ImageViewBuilder(this->_device)
                            .allocatedImage(texture)
                            .aspect_color()
                            .managed_by(*this->_manager)
                            .build();

    // copy staging buffer to texture image
    this->_immSubmit(
        CommandType::TRANSFER_CMD,
        [texture,
         buffer = this->_pixelBuffer.buffer](VkCommandBuffer const cmdBuffer) {
            transition_image_layout(cmdBuffer, texture.image, texture.format,
                                    VK_IMAGE_LAYOUT_UNDEFINED,
                                    VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);

            copy_buffer_to_image(cmdBuffer, buffer, texture.image,
                                 texture.extent);
        });

    // clean up the staging buffer after transfer
    vmaDestroyBuffer(this->_allocator, this->_pixelBuffer.buffer,
                     this->_pixelBuffer.allocation);

    // generate mipmaps, if possible/requested
    if (this->_mipLevels > 1) {
        // Transitioned to VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL during
        // mipmap generation!
        this->_generate_mip_maps(texture);
    } else {
        // final transition to prepare image for shader access
        // submit to graphics queue b/c of shader pipeline stage mask
        this->_immSubmit(CommandType::GRAPHICS_CMD,
                         [texture](VkCommandBuffer const cmdBuffer) {
                             transition_image_layout(
                                 cmdBuffer, texture.image, texture.format,
                                 VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                                 VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
                         });
    }

    return texture;
}

TextureBuilder& TextureBuilder::managed_by(ObjectManager& manager) {
    this->_manager = &manager;
    return *this;
}

TextureBuilder& TextureBuilder::from_file(const std::filesystem::path& file) {
    this->_file = file;
    this->_source = TextureSource::FILE;
    return *this;
}

TextureBuilder&
TextureBuilder::from_buffer(const std::span<const std::byte> bytes,
                            const std::size_t offset,
                            const std::size_t length) {
    // copy the bytes!~
    this->_bytes.insert(this->_bytes.begin(), bytes.cbegin(), bytes.cend());
    this->_byteOffset = offset;
    this->_byteLength = length;

    this->_source = TextureSource::BUFFER;
    return *this;
}

TextureBuilder& TextureBuilder::solid_color(const glm::vec4& color) {
    this->_color = color;
    this->_source = TextureSource::COLOR;
    return *this;
}

TextureBuilder& TextureBuilder::pattern_checkerboard(
    const glm::vec4& color /*= {1.f, 0.f, 1.f, 1.f}*/) {
    this->_color = color;
    this->_source = TextureSource::CHECKERBOARD;
    return *this;
}

TextureBuilder& TextureBuilder::mip_mapped() {
    this->_mipMapped = true;
    return *this;
}

TextureBuilder& TextureBuilder::sample_count(const VkSampleCountFlags samples) {
    this->_samples = samples;
    return *this;
}

TextureBuilder& TextureBuilder::format(VkFormat format) {
    this->_format = format;
    return *this;
}

/* Helper methods ----------------------------------------------------------- */

void TextureBuilder::_upload_data(const void* const data) {
    if (!data) {
        throw std::runtime_error("failed to load texture data!");
    }

    /* -- Copy Pixels to Host-Visible Staging Buffer -- */

    VkDeviceSize textureSizeBytes = this->_textureExtent.width *
                                    this->_textureExtent.height *
                                    this->_textureExtent.depth;

    switch (this->_format) {
    case VK_FORMAT_R32G32B32A32_SFLOAT:
        textureSizeBytes *= 16;
        break;
    case VK_FORMAT_R8G8B8A8_SRGB:
    case VK_FORMAT_R8G8B8A8_UNORM:
        textureSizeBytes *= 4; // 4 bytes per pixel (RGBA)
        break;
    default:
        throw std::runtime_error(std::format("Texture format not supported {}",
                                             string_VkFormat(this->_format)));
    }

    this->_pixelBuffer = BufferBuilder(this->_allocator)
                             .size(textureSizeBytes)
                             .usage(VK_BUFFER_USAGE_TRANSFER_SRC_BIT)
                             .alloc_flags(VMA_ALLOCATION_CREATE_MAPPED_BIT)
                             .memory_usage(VMA_MEMORY_USAGE_CPU_TO_GPU)
                             .build();

    // destructuring-bind!! :D
    const auto [buffer, allocation, allocationInfo] = this->_pixelBuffer;

    // need to treat allocation as opaque pointer, don't try to reach inside!
    memcpy(allocationInfo.pMappedData, data, textureSizeBytes);
    vmaFlushAllocation(this->_allocator, allocation, allocationInfo.offset,
                       allocationInfo.size);
}

void TextureBuilder::_load_from_file() {
    int texWidth = 0, texHeight = 0, texChannels = 0;
    void* pixels = nullptr;

    switch (this->_format) {
    case VK_FORMAT_R32G32B32A32_SFLOAT:
        pixels = stbi_loadf(this->_file.c_str(), &texWidth, &texHeight,
                            &texChannels, STBI_rgb_alpha);
        break;
    case VK_FORMAT_R8G8B8A8_SRGB:
    case VK_FORMAT_R8G8B8A8_UNORM:
        pixels = stbi_load(this->_file.c_str(), &texWidth, &texHeight,
                           &texChannels, STBI_rgb_alpha);
        break;
    default:
        throw std::runtime_error(std::format("Texture format not supported {}",
                                             string_VkFormat(this->_format)));
    }

    this->_textureExtent = {static_cast<uint32_t>(texWidth),
                            static_cast<uint32_t>(texHeight), 1};
    this->_upload_data(pixels);

    // clean up after stb
    stbi_image_free(pixels);
}

void TextureBuilder::_load_from_buffer() {
    int texWidth = 0, texHeight = 0, texChannels = 0;
    void* pixels = nullptr;

    switch (this->_format) {
    case VK_FORMAT_R32G32B32A32_SFLOAT:
        pixels = stbi_loadf_from_memory(
            reinterpret_cast<const stbi_uc*>(this->_bytes.data() +
                                             this->_byteOffset),
            static_cast<int>(this->_byteLength), &texWidth, &texHeight,
            &texChannels, STBI_rgb_alpha);
        break;
    case VK_FORMAT_R8G8B8A8_SRGB:
    case VK_FORMAT_R8G8B8A8_UNORM:
        pixels = stbi_load_from_memory(
            reinterpret_cast<const stbi_uc*>(this->_bytes.data() +
                                             this->_byteOffset),
            static_cast<int>(this->_byteLength), &texWidth, &texHeight,
            &texChannels, STBI_rgb_alpha);
        break;
    default:
        throw std::runtime_error(std::format("Texture format not supported {}",
                                             string_VkFormat(this->_format)));
    }

    this->_textureExtent = {static_cast<uint32_t>(texWidth),
                            static_cast<uint32_t>(texHeight), 1};
    this->_upload_data(pixels);

    // clean up after stb
    stbi_image_free(pixels);
}

void TextureBuilder::_load_solid_color() {
    const auto color = glm::packUnorm4x8(this->_color);
    this->_textureExtent = {1, 1, 1};

    // override user format setting
    this->_format = VK_FORMAT_R8G8B8A8_SRGB;

    this->_upload_data(&color);
}

void TextureBuilder::_generate_checkerboard() {
    const auto color = glm::packUnorm4x8(this->_color);
    this->_textureExtent = {16, 16, 1};

    const auto black = glm::packUnorm4x8({0.f, 0.f, 0.f, 1.f});
    std::array<uint32_t, 16 * 16> pixels = {}; // 16 x 16 checkerboard texture
    for (std::size_t x = 0; x < 16; ++x) {
        for (std::size_t y = 0; y < 16; ++y) {
            // color when row XOR col is even
            pixels.at(y * 16 + x) = ((x % 2) ^ (y % 2)) ? color : black;
        }
    }

    // override user format setting
    this->_format = VK_FORMAT_R8G8B8A8_SRGB;

    this->_upload_data(pixels.data());
}

void TextureBuilder::_generate_mip_maps(const AllocatedImage& texture) {
    // check if image format supports linear blitting
    VkFormatProperties formatProperties;
    vkGetPhysicalDeviceFormatProperties(this->_physicalDevice, this->_format,
                                        &formatProperties);

    if (!(formatProperties.optimalTilingFeatures &
          VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT)) {
        throw std::runtime_error(
            "texture format does not support linear blitting!");
    }

    // vkCmdBlitImage is considered a transfer operation, but must be submitted
    // to a queue with graphics capability
    this->_immSubmit(
        CommandType::GRAPHICS_CMD,
        [extent = this->_textureExtent, mipLevels = this->_mipLevels,
         texture](VkCommandBuffer const cmdBuffer) {
            /* -- Set Up Image Memory Barrier for Transitions -- */

            // we'll reuse this barrier (and most of its initial values) for
            // each transition
            VkImageMemoryBarrier2 barrier{};
            barrier = {
                .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,

                // stage and access masks vary by mip level (see below)

                .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
                .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,

                .image = texture.image,
                .subresourceRange =
                    {
                        .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,

                        // base mip level varies in loop below
                        .levelCount = 1,

                        .baseArrayLayer = 0,
                        .layerCount = VK_REMAINING_ARRAY_LAYERS,
                    },
            };

            VkDependencyInfo depInfo{};
            depInfo = {
                .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,

                .imageMemoryBarrierCount = 1,
                .pImageMemoryBarriers = &barrier,
            };

            /* -- Begin Recording -- */

            int32_t mipWidth = static_cast<int32_t>(extent.width),
                    mipHeight = static_cast<int32_t>(extent.height);

            for (uint32_t i = 1; i < mipLevels; ++i) {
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

                vkCmdPipelineBarrier2(cmdBuffer, &depInfo);

                /* --  Blit From Previous Level to Current -- */

                VkImageBlit blit{};
                blit = {
                    .srcSubresource =
                        {
                            .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
                            .mipLevel = i - 1,
                            .baseArrayLayer = 0,
                            .layerCount = 1,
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
                            .layerCount = 1,
                        },
                    .dstOffsets =
                        {
                            {0, 0, 0},
                            // each mip level half the size of previous, avoid 0
                            // dimensions
                            {std::max(mipWidth / 2, 1),
                             std::max(mipHeight / 2, 1), 1},
                        },
                };

                vkCmdBlitImage(cmdBuffer, texture.image,
                               VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                               texture.image,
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

                vkCmdPipelineBarrier2(cmdBuffer, &depInfo);

                // halve the next mip level size
                // Note: For non-square images, once the smaller dimension
                // reaches 1, it should remain there for all remaining mip
                // levels.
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

            barrier.subresourceRange.baseMipLevel = mipLevels - 1;

            vkCmdPipelineBarrier2(cmdBuffer, &depInfo);
        });
}

} // namespace vxn::vkutils
