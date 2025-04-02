/**
 * @file SamplerBuilder.cpp
 * @author Vincent Marias <qtf0x@pm.me>
 * @brief Part of the VixEn rendering engine.
 *
 * @desc
 * @copyright (c) 2025 Vincent Marias. All rights reserved.
 */

#include "SamplerBuilder.hpp"

#include <algorithm> // for clamp
#include <stdexcept> // for invalid_argument

namespace vxn::vkutils {

SamplerBuilder::SamplerBuilder(VkDevice const device,
                               VkPhysicalDevice const physicalDevice)
    : _device(device) {
    if (device == VK_NULL_HANDLE || physicalDevice == VK_NULL_HANDLE) {
        throw std::invalid_argument(
            "Invalid device handle passed to SamplerBuilder");
    }

    // need to know device capabilities
    VkPhysicalDeviceProperties properties = {};
    vkGetPhysicalDeviceProperties(physicalDevice, &properties);
    this->_maxAnisotropy = properties.limits.maxSamplerAnisotropy;
};

VkSampler SamplerBuilder::build() const {
    // attempt to create object
    VkSampler sampler = {};
    VK_CHECK(
        vkCreateSampler(this->_device, &this->_createInfo, nullptr, &sampler));

    // push delete functor
    if (this->_manager) {
        this->_manager->register_deletor([device = this->_device, sampler]() {
            vkDestroySampler(device, sampler, nullptr);
        });
    }

    return sampler;
}

/* Miscellany --------------------------------------------------------------- */

SamplerBuilder& SamplerBuilder::managed_by(ObjectManager& manager) {
    this->_manager = &manager;
    return *this;
}

/* Create Info -------------------------------------------------------------- */

SamplerBuilder& SamplerBuilder::filters(const VkFilter magFilter,
                                        const VkFilter minFilter) {
    this->_createInfo.magFilter = magFilter;
    this->_createInfo.minFilter = minFilter;
    return *this;
}

SamplerBuilder& SamplerBuilder::mipmap_nearest() {
    this->_createInfo.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
    return *this;
}

SamplerBuilder& SamplerBuilder::mipmap_linear() {
    this->_createInfo.mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR;
    return *this;
}

SamplerBuilder& SamplerBuilder::mipmap_mode(const VkSamplerMipmapMode mode) {
    this->_createInfo.mipmapMode = mode;
    return *this;
}

SamplerBuilder& SamplerBuilder::texture_wrap(const VkSamplerAddressMode wrapS,
                                             const VkSamplerAddressMode wrapT) {
    this->_createInfo.addressModeU = wrapS;
    this->_createInfo.addressModeV = wrapT;
    return *this;
}

SamplerBuilder& SamplerBuilder::texture_wrap(const VkSamplerAddressMode wrapS,
                                             const VkSamplerAddressMode wrapT,
                                             const VkSamplerAddressMode wrapR) {
    this->_createInfo.addressModeU = wrapS;
    this->_createInfo.addressModeV = wrapT;
    this->_createInfo.addressModeW = wrapR;
    return *this;
}

SamplerBuilder& SamplerBuilder::mip_lod_bias(const float bias) {
    this->_createInfo.mipLodBias = bias;
    return *this;
}

SamplerBuilder&
SamplerBuilder::anisotropic_filtering(const float maxAnisotropy) {
    this->_createInfo.anisotropyEnable = VK_TRUE;
    this->_createInfo.maxAnisotropy =
        std::clamp(maxAnisotropy, 0.f, this->_maxAnisotropy);
    return *this;
}

SamplerBuilder& SamplerBuilder::anisotropic_filtering_max() {
    return this->anisotropic_filtering(this->_maxAnisotropy);
}

} // namespace vxn::vkutils
