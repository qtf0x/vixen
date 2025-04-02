/**
 * @file SamplerBuilder.hpp
 * @author Vincent Marias <qtf0x@pm.me>
 * @brief Part of the VixEn rendering engine.
 *
 * @desc
 * @copyright (c) 2025 Vincent Marias. All rights reserved.
 */

#pragma once

#include "../vk_types.hpp"
#include "ObjectManager.hpp"

namespace vxn::vkutils {

class SamplerBuilder {
  public:
    explicit SamplerBuilder(VkDevice device, VkPhysicalDevice physicalDevice);

    /**
     * Builds the VkSampler object by calling the appropriate driver function.
     * Checks for errors in object creation; throws if one occurs. Will also
     * throw if one of the required options isn't set, and error message will
     * describe which one was missed. If a stack of deletors was provided
     * previously, the appropriate functor will be pushed onto it.
     */
    [[nodiscard]] VkSampler build() const;

    /**
     * This object's lifetime will be managed by the specified object manager
     * (i.e., destruction will occur when the manager gets flushed).
     */
    SamplerBuilder& managed_by(ObjectManager& manager);

    /* Create Info ---------------------------------------------------------- */

    SamplerBuilder& filters(VkFilter magFilter, VkFilter minFilter);

    SamplerBuilder& mipmap_nearest();
    SamplerBuilder& mipmap_linear();
    SamplerBuilder& mipmap_mode(VkSamplerMipmapMode mode);

    SamplerBuilder& texture_wrap(VkSamplerAddressMode wrapS,
                                 VkSamplerAddressMode wrapT);
    SamplerBuilder& texture_wrap(VkSamplerAddressMode wrapS,
                                 VkSamplerAddressMode wrapT,
                                 VkSamplerAddressMode wrapR);

    SamplerBuilder& mip_lod_bias(float bias);

    SamplerBuilder& anisotropic_filtering(float maxAnisotropy);
    SamplerBuilder& anisotropic_filtering_max();

  private:
    /** Logical device to use for creation/deletion of object */
    VkDevice _device = VK_NULL_HANDLE;
    float _maxAnisotropy = 0.f;

    ObjectManager* _manager = nullptr;

    /**
     * Default values for sampler creation. All options have reasonable defaults
     * for texture sampling, but users might want to adjust some things.
     */
    VkSamplerCreateInfo _createInfo = {
        .sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
        .pNext = nullptr,
        .flags = 0,

        // filters for over- and under-sampling
        // only options are nearest and linear
        .magFilter = VK_FILTER_LINEAR,
        .minFilter = VK_FILTER_LINEAR,

        .mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR,

        // transformation mode for sampling outside texture boundaries
        .addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
        .addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
        .addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,

        // allows us to force offset the chosen LOD
        .mipLodBias = 0.f,

        // anisotropic filtering for handling undersampling at oblique
        // angles
        .anisotropyEnable = VK_FALSE,
        .maxAnisotropy = 0.f,

        // if enabled, texels first compared to a value, result used in
        // filtering operations
        .compareEnable = VK_FALSE,
        .compareOp = VK_COMPARE_OP_ALWAYS,

        .minLod = 0.f,
        .maxLod = VK_LOD_CLAMP_NONE,

        // color used for clamp-to-border transformation
        // can be black, white, or transparent, float or int
        .borderColor = VK_BORDER_COLOR_INT_OPAQUE_BLACK,

        // almost always use normalized [0, 1) coordinates
        .unnormalizedCoordinates = VK_FALSE,
    };
};

} // namespace vxn::vkutils
