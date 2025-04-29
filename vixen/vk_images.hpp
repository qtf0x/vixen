#pragma once

#include "vk_types.hpp"

#include <array>
#include <ranges>
#include <vector>

namespace vxn::vkutils {

constexpr std::array POSSIBLE_SAMPLE_COUNTS = {
    VK_SAMPLE_COUNT_1_BIT,  VK_SAMPLE_COUNT_2_BIT,  VK_SAMPLE_COUNT_4_BIT,
    VK_SAMPLE_COUNT_8_BIT,  VK_SAMPLE_COUNT_16_BIT, VK_SAMPLE_COUNT_32_BIT,
    VK_SAMPLE_COUNT_64_BIT,
};

const std::unordered_map<VkSampleCountFlagBits, u32> SAMPLE_COUNT_INTS = {
    {VK_SAMPLE_COUNT_1_BIT, 1u},   {VK_SAMPLE_COUNT_2_BIT, 2u},
    {VK_SAMPLE_COUNT_4_BIT, 4u},   {VK_SAMPLE_COUNT_8_BIT, 8u},
    {VK_SAMPLE_COUNT_16_BIT, 16u}, {VK_SAMPLE_COUNT_32_BIT, 32u},
    {VK_SAMPLE_COUNT_64_BIT, 64u},
};

std::vector<VkSampleCountFlagBits>
getRenderAvailSampleCounts(const VkPhysicalDeviceProperties& props);

std::string sampleCountStr(VkSampleCountFlagBits cnt);

bool has_stencil_component(const VkFormat format);

void transition_image_layout(
    const VkCommandBuffer commandBuffer, const VkImage image,
    const VkFormat format, const VkImageLayout oldLayout,
    const VkImageLayout newLayout,
    const uint32_t mipLevels = VK_REMAINING_MIP_LEVELS);

void copy_image_to_image(const VkCommandBuffer cmdBuffer,
                         const VkImage srcImage, const VkExtent2D srcExtent,
                         const VkImage dstImage, const VkExtent2D dstExtent,
                         const uint32_t srcMipLevel = 0,
                         const uint32_t dstMipLevel = 0);

void copy_buffer_to_image(VkCommandBuffer cmdBuffer, VkBuffer buffer,
                          VkImage image, VkExtent3D imgExtent);

auto calc_mip_levels(VkExtent2D dimensions) -> std::uint32_t;

void generate_mip_maps(VkCommandBuffer const commandBuffer,
                       AllocatedImage image);

} // namespace vxn::vkutils
