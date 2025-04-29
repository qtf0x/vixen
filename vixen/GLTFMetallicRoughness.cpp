/**
 * @file GLTFMetallicRoughness.cpp
 * @author Vincent Marias <qtf0x@pm.me>
 * @brief Part of the VixEn rendering engine.
 *
 * @desc
 * @copyright (c) 2025 Vincent Marias. All rights reserved.
 */

#include "GLTFMetallicRoughness.hpp"

#include "VulkanEngine.hpp"
#include "vk_builders/DescriptorSetLayoutBuilder.hpp"
#include "vk_builders/GraphicsPipelineBuilder.hpp"
#include "vk_builders/PipelineLayoutBuilder.hpp"
#include "vk_builders/ShaderModuleBuilder.hpp"

namespace vxn {

void GLTFMetallicRoughness::build_pipelines(VulkanEngine* const engine) {
    const auto meshFragShader =
        vkutils::ShaderModuleBuilder(engine->get_logical_device(),
                                     "assets/shaders/mesh.frag.spv")
            .build();
    const auto meshVertShader =
        vkutils::ShaderModuleBuilder(engine->get_logical_device(),
                                     "assets/shaders/mesh.vert.spv")
            .build();

    // push constants externally defined
    constexpr VkPushConstantRange pushRange = {
        .stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT,
        .offset = 0,
        .size = sizeof(vkutils::GPUDrawPushConstants),
    };

    // build per-material descriptor set (slot 1)
    // used by both vertex and fragment shader
    this->_materialLayout =
        vkutils::DescriptorSetLayoutBuilder(engine->get_logical_device())
            .add_binding(0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER)
            .add_binding(1, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE) // color image
            .add_binding(2, VK_DESCRIPTOR_TYPE_SAMPLER)
            .add_binding(3, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE) // metal-rough
            .add_binding(4, VK_DESCRIPTOR_TYPE_SAMPLER)
            .add_binding(5, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE) // occlusion
            .add_binding(6, VK_DESCRIPTOR_TYPE_SAMPLER)
            .add_binding(7, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE) // normals
            .add_binding(8, VK_DESCRIPTOR_TYPE_SAMPLER)
            .add_binding(9, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE) // emissive
            .add_binding(10, VK_DESCRIPTOR_TYPE_SAMPLER)
            .managed_by(engine->get_global_manager())
            .build();

    // create single layout shared by both pipelines
    const auto pipelineLayout =
        vkutils::PipelineLayoutBuilder(engine->get_logical_device())
            // slot 0 is filled by scene-global descriptors
            .descriptor_set_layout(engine->get_scene_layout())
            .descriptor_set_layout(this->_materialLayout)
            .push_constant_range(pushRange)
            .managed_by(engine->get_global_manager())
            .build();

    this->_opaquePipeline.layout = pipelineLayout;
    this->_opaquePipelineSampleShading.layout = pipelineLayout;
    this->_transparentPipeline.layout = pipelineLayout;
    this->_transparentPipelineSampleShading.layout = pipelineLayout;

    // use almost exactly the same builder for both pipelines
    auto builder =
        vkutils::GraphicsPipelineBuilder(engine->get_logical_device())
            .shader_stage(VK_SHADER_STAGE_VERTEX_BIT, meshVertShader)
            .shader_stage(VK_SHADER_STAGE_FRAGMENT_BIT, meshFragShader)
            .color_format(engine->getColorAttachment().format)
            .depth_format(engine->getDepthAttachment().format)
            .dynamic_state(VK_DYNAMIC_STATE_VIEWPORT)
            .dynamic_state(VK_DYNAMIC_STATE_SCISSOR)
            .dynamic_state(VK_DYNAMIC_STATE_RASTERIZATION_SAMPLES_EXT)
            .layout(pipelineLayout)
            .managed_by(engine->get_global_manager());

    { // opaque pipeline with alpha blending
        vkutils::GraphicsPipelineBuilder opaqueBuilder =
            builder.enable_alpha_blending().enable_depth_test(
                VK_TRUE, VK_COMPARE_OP_GREATER_OR_EQUAL);

        this->_opaquePipeline.pipeline = opaqueBuilder.build();

        this->_opaquePipelineSampleShading.pipeline =
            opaqueBuilder
                .enable_sample_shading(engine->getSampleShadingMinFrac())
                .build();
    }

    { // transparent pipeline with additive blending and no depth write
        vkutils::GraphicsPipelineBuilder transparentBuilder =
            builder.enable_additive_blending().enable_depth_test(
                VK_FALSE, VK_COMPARE_OP_GREATER_OR_EQUAL);

        this->_transparentPipeline.pipeline = transparentBuilder.build();

        this->_transparentPipelineSampleShading.pipeline =
            transparentBuilder
                .enable_sample_shading(engine->getSampleShadingMinFrac())
                .build();
    }

    // destroy the shader modules as early as possible
    vkDestroyShaderModule(engine->get_logical_device(), meshFragShader,
                          nullptr);
    vkDestroyShaderModule(engine->get_logical_device(), meshVertShader,
                          nullptr);
}

vkutils::MaterialInstance GLTFMetallicRoughness::create_material(
    VkDevice const device, const vkutils::MaterialPass passType,
    const Resources& resources,
    vkutils::DescriptorAllocatorGrowable& allocator) {
    vkutils::MaterialInstance matInstance = {
        .descriptorSet = allocator.allocate(this->_materialLayout),
        .passType = passType,
    };

    switch (passType) {
    case vkutils::MaterialPass::OPAQUE:
        matInstance.matPipeline = &this->_opaquePipeline;
        matInstance.matPipelineSampleShading = &this->_opaquePipelineSampleShading;
        break;
    case vkutils::MaterialPass::TRANSPARENT:
        matInstance.matPipeline = &this->_transparentPipeline;
        matInstance.matPipelineSampleShading = &this->_transparentPipelineSampleShading;
        break;
    default:
        throw std::invalid_argument(
            "Unrecognized material pass type handled by GLTFMetallicRoughness");
    }

    // update the descriptor set
    this->_descriptorWriter.clear();

    this->_descriptorWriter.write_buffer(
        0, resources.uniformBuffer, sizeof(ConstantsUBO),
        resources.uniformBufferOffset, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER);

    this->_descriptorWriter.write_image(
        1, resources.colorImage.imageView, VK_NULL_HANDLE,
        VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
        VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE);
    this->_descriptorWriter.write_image(
        2, VK_NULL_HANDLE, resources.colorSampler, VK_IMAGE_LAYOUT_UNDEFINED,
        VK_DESCRIPTOR_TYPE_SAMPLER);

    this->_descriptorWriter.write_image(
        3, resources.metalRoughImage.imageView, VK_NULL_HANDLE,
        VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
        VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE);
    this->_descriptorWriter.write_image(
        4, VK_NULL_HANDLE, resources.metalRoughSampler,
        VK_IMAGE_LAYOUT_UNDEFINED, VK_DESCRIPTOR_TYPE_SAMPLER);

    this->_descriptorWriter.write_image(
        5, resources.occlusionImage.imageView, VK_NULL_HANDLE,
        VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
        VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE);
    this->_descriptorWriter.write_image(
        6, VK_NULL_HANDLE, resources.occlusionSampler,
        VK_IMAGE_LAYOUT_UNDEFINED, VK_DESCRIPTOR_TYPE_SAMPLER);

    this->_descriptorWriter.write_image(
        7, resources.normalImage.imageView, VK_NULL_HANDLE,
        VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
        VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE);
    this->_descriptorWriter.write_image(
        8, VK_NULL_HANDLE, resources.normalSampler, VK_IMAGE_LAYOUT_UNDEFINED,
        VK_DESCRIPTOR_TYPE_SAMPLER);

    this->_descriptorWriter.write_image(
        9, resources.emissiveImage.imageView, VK_NULL_HANDLE,
        VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
        VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE);
    this->_descriptorWriter.write_image(
        10, VK_NULL_HANDLE, resources.emissiveSampler,
        VK_IMAGE_LAYOUT_UNDEFINED, VK_DESCRIPTOR_TYPE_SAMPLER);

    this->_descriptorWriter.update_set(device, matInstance.descriptorSet);

    return matInstance;
}

} // namespace vxn
