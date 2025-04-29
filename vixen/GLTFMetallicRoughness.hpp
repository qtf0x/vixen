/**
 * @file GLTFMetallicRoughness.hpp
 * @author Vincent Marias <qtf0x@pm.me>
 * @brief Part of the VixEn rendering engine.
 *
 * @desc
 * @copyright (c) 2025 Vincent Marias. All rights reserved.
 */

#pragma once

#include "DescriptorAllocatorGrowable.hpp"
#include "DescriptorWriter.hpp"
#include "vk_types.hpp"

namespace vxn {

class VulkanEngine; // forward declaration

class GLTFMetallicRoughness {
  public:
    struct ConstantsUBO {
        // used to multiply the color image
        alignas(16) glm::vec4 colorFactors = glm::vec4{0.f};

        // has roughness and metalness parameters in G and B, respectively
        alignas(16) glm::vec4 metalRoughFactors = glm::vec4{0.f};
    };

    /** Descriptors we need to bind for this material to use. */
    struct Resources {
        vkutils::AllocatedImage colorImage = {};
        VkSampler colorSampler = VK_NULL_HANDLE;

        vkutils::AllocatedImage metalRoughImage = {};
        VkSampler metalRoughSampler = VK_NULL_HANDLE;

        vkutils::AllocatedImage occlusionImage = {};
        VkSampler occlusionSampler = VK_NULL_HANDLE;

        vkutils::AllocatedImage normalImage = {};
        VkSampler normalSampler = VK_NULL_HANDLE;

        vkutils::AllocatedImage emissiveImage = {};
        VkSampler emissiveSampler = VK_NULL_HANDLE;

        VkBuffer uniformBuffer = VK_NULL_HANDLE;
        uint32_t uniformBufferOffset = 0;
    };

    /**
     * @param[in] engine Used to get device, descriptor set layouts, and render
     * attachments
     *
     * @brief Compiles the PBR pipelines for this material.
     */
    void build_pipelines(VulkanEngine* engine);

    /**
     * @param[in] device Used for updating the descriptor set
     * @param[in] passType Which type of material pass
     * @param[in] resources Textures and buffers to bind
     * @param[in,out] allocator An allocator to create the descriptor set
     * @return A new metallic-roughness material.
     *
     * @brief Creates a metallic-roughness material that can be applied to an
     * object for rendering. Requires resources to bind, and that
     * GLTFMetallicRoughness::build_pipelines was called at some point earlier.
     */
    vkutils::MaterialInstance
    create_material(VkDevice device, vkutils::MaterialPass passType,
                    const Resources& resources,
                    vkutils::DescriptorAllocatorGrowable& allocator);

  private:
    vkutils::MaterialPipeline _opaquePipeline = {};
    vkutils::MaterialPipeline _opaquePipelineSampleShading = {};
    vkutils::MaterialPipeline _transparentPipeline = {};
    vkutils::MaterialPipeline _transparentPipelineSampleShading = {};

    VkDescriptorSetLayout _materialLayout = VK_NULL_HANDLE;

    vkutils::DescriptorWriter _descriptorWriter = {};
};

} // namespace vxn
