#include "GraphicsPipelineBuilder.hpp"

#include <format>
#include <functional> // for function, bind
#include <stdexcept>  // for logic_error, runtime_error

namespace vxn::vkutils {

// for indexing _requiredOptions
// enum : uint32_t { OPTION_IMAGE, OPTION_FORMAT, OPTION_ASPECT };

GraphicsPipelineBuilder::GraphicsPipelineBuilder(VkDevice const device)
    : _device{device} {
    if (!device) {
        throw std::invalid_argument(
            "Invalid device handle passed to GraphicsPipelineBuilder");
    }
}

VkPipeline GraphicsPipelineBuilder::build() {
    // check for all required options
    // if (!this->_requiredOptions.all()) {
    //    throw std::logic_error(std::format(
    //        "Required options not set for GraphicsPipelineBuilder: {} {} {}",
    //        this->_requiredOptions.test(OPTION_IMAGE) ? "" : "image",
    //        this->_requiredOptions.test(OPTION_FORMAT) ? "" : "format",
    //        this->_requiredOptions.test(OPTION_ASPECT) ? "" : "aspect"));
    //}

    // make sure that all internal pointers are correct before using them
    this->_update_dynamic_states();
    this->_update_shader_stages();

    this->_colorBlendState.pAttachments = &this->_colorBlendAttachment;

    this->_createInfo.pNext = &this->_renderInfo;

    this->_createInfo.pVertexInputState = &this->_vertexInputState;
    this->_createInfo.pInputAssemblyState = &this->_inputAssemblyState;
    this->_createInfo.pTessellationState = &this->_tessellationState;
    this->_createInfo.pViewportState = &this->_viewportState;
    this->_createInfo.pRasterizationState = &this->_rasterizationState;
    this->_createInfo.pMultisampleState = &this->_multisampleState;
    this->_createInfo.pDepthStencilState = &this->_depthStencilState;
    this->_createInfo.pColorBlendState = &this->_colorBlendState;
    this->_createInfo.pDynamicState = &this->_dynamicState;

    // attempt to create object
    VkPipeline pipeline = VK_NULL_HANDLE;
    VK_CHECK(vkCreateGraphicsPipelines(this->_device, VK_NULL_HANDLE, 1,
                                       &this->_createInfo, this->_allocator,
                                       &pipeline));

    // push delete functor
    if (this->_manager) {
        this->_manager->register_deletor(std::bind(
            vkDestroyPipeline, this->_device, pipeline, this->_allocator));
    }

    return pipeline;
}

GraphicsPipelineBuilder&
GraphicsPipelineBuilder::allocator(const VkAllocationCallbacks* allocator) {
    this->_allocator = allocator;
    return *this;
}

GraphicsPipelineBuilder&
GraphicsPipelineBuilder::managed_by(ObjectManager& manager) {
    this->_manager = &manager;
    return *this;
}

/* Option Setters ----------------------------------------------------------- */

GraphicsPipelineBuilder&
GraphicsPipelineBuilder::flags(const VkPipelineCreateFlags flags) {
    this->_createInfo.flags = flags;
    return *this;
}

GraphicsPipelineBuilder&
GraphicsPipelineBuilder::flag(const VkPipelineCreateFlagBits flag_bit) {
    this->_createInfo.flags |= flag_bit;
    return *this;
}

GraphicsPipelineBuilder&
GraphicsPipelineBuilder::layout(const VkPipelineLayout layout) {
    this->_createInfo.layout = layout;
    return *this;
}

GraphicsPipelineBuilder&
GraphicsPipelineBuilder::color_format(const VkFormat format) {
    this->_colorAttachmentFormat = format;
    this->_renderInfo.colorAttachmentCount = 1;
    this->_renderInfo.pColorAttachmentFormats = &this->_colorAttachmentFormat;

    return *this;
}

GraphicsPipelineBuilder&
GraphicsPipelineBuilder::depth_format(const VkFormat format) {
    this->_renderInfo.depthAttachmentFormat = format;
    return *this;
}

GraphicsPipelineBuilder&
GraphicsPipelineBuilder::stencil_format(const VkFormat format) {
    this->_renderInfo.stencilAttachmentFormat = format;
    return *this;
}

GraphicsPipelineBuilder& GraphicsPipelineBuilder::shader_stage(
    const VkShaderStageFlagBits stage, const VkShaderModule module,
    const std::string entryPoint /*= "main"*/) {
    this->_shaderStages.push_back({
        .sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
        .pNext = nullptr,
        .flags = 0,

        .stage = stage,
        .module = module,
        .pName = entryPoint.c_str(),

        .pSpecializationInfo = nullptr,
    });

    this->_update_shader_stages();

    return *this;
}

GraphicsPipelineBuilder&
GraphicsPipelineBuilder::dynamic_state(const VkDynamicState state) {
    this->_dynamicStates.push_back(state);
    this->_update_dynamic_states();

    return *this;
}

GraphicsPipelineBuilder& GraphicsPipelineBuilder::dynamic_states(
    const std::span<const VkDynamicState> states) {
    this->_dynamicStates.insert(this->_dynamicStates.begin(), states.cbegin(),
                                states.cend());
    this->_update_dynamic_states();

    return *this;
}

GraphicsPipelineBuilder& GraphicsPipelineBuilder::primitive_topology(
    const VkPrimitiveTopology topology) {
    this->_inputAssemblyState.topology = topology;
    return *this;
}

GraphicsPipelineBuilder&
GraphicsPipelineBuilder::static_viewport(const VkViewport viewport) {
    this->_viewport = viewport;
    this->_viewportState.pViewports = &this->_viewport;
    return *this;
}

GraphicsPipelineBuilder&
GraphicsPipelineBuilder::static_scissor(const VkRect2D scissor) {
    this->_scissor = scissor;
    this->_viewportState.pScissors = &this->_scissor;
    return *this;
}

GraphicsPipelineBuilder&
GraphicsPipelineBuilder::polygon_mode(const VkPolygonMode mode) {
    this->_rasterizationState.polygonMode = mode;
    return *this;
}

GraphicsPipelineBuilder& GraphicsPipelineBuilder::culling(
    const VkCullModeFlags mode,
    const VkFrontFace face /*= VK_FRONT_FACE_COUNTER_CLOCKWISE*/) {
    this->_rasterizationState.cullMode = mode;
    this->_rasterizationState.frontFace = face;

    return *this;
}

GraphicsPipelineBuilder& GraphicsPipelineBuilder::enable_multisampling(
    const VkSampleCountFlagBits sampleCount) {
    this->_multisampleState.rasterizationSamples = sampleCount;

    return *this;
}

GraphicsPipelineBuilder&
GraphicsPipelineBuilder::enable_sample_shading(const float minFraction) {
    this->_multisampleState.sampleShadingEnable = VK_TRUE;
    this->_multisampleState.minSampleShading =
        std::clamp(minFraction, 0.f, 1.f);

    return *this;
}

GraphicsPipelineBuilder&
GraphicsPipelineBuilder::enable_depth_test(const VkBool32 depthWriteEnable,
                                           const VkCompareOp op) {
    this->_depthStencilState.depthTestEnable = VK_TRUE;
    this->_depthStencilState.depthWriteEnable = depthWriteEnable;
    this->_depthStencilState.depthCompareOp = op;

    return *this;
}
GraphicsPipelineBuilder& GraphicsPipelineBuilder::disable_blending() {
    this->_colorBlendAttachment.blendEnable = VK_FALSE;
    return *this;
}

GraphicsPipelineBuilder& GraphicsPipelineBuilder::enable_additive_blending() {
    this->_colorBlendAttachment.blendEnable = VK_TRUE;

    // RBG
    this->_colorBlendAttachment.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
    this->_colorBlendAttachment.dstColorBlendFactor = VK_BLEND_FACTOR_ONE;
    this->_colorBlendAttachment.colorBlendOp = VK_BLEND_OP_ADD;

    // alpha
    this->_colorBlendAttachment.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
    this->_colorBlendAttachment.dstAlphaBlendFactor = VK_BLEND_FACTOR_ZERO;
    this->_colorBlendAttachment.alphaBlendOp = VK_BLEND_OP_ADD;

    this->_colorBlendAttachment.colorWriteMask =
        VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
        VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;

    return *this;
}

GraphicsPipelineBuilder& GraphicsPipelineBuilder::enable_alpha_blending() {
    this->_colorBlendAttachment.blendEnable = VK_TRUE;

    // RBG
    this->_colorBlendAttachment.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
    this->_colorBlendAttachment.dstColorBlendFactor =
        VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    this->_colorBlendAttachment.colorBlendOp = VK_BLEND_OP_ADD;

    // alpha
    this->_colorBlendAttachment.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
    this->_colorBlendAttachment.dstAlphaBlendFactor = VK_BLEND_FACTOR_ZERO;
    this->_colorBlendAttachment.alphaBlendOp = VK_BLEND_OP_ADD;

    this->_colorBlendAttachment.colorWriteMask =
        VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
        VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;

    return *this;
}

/* Private Helpers ---------------------------------------------------------- */

void GraphicsPipelineBuilder::_update_shader_stages() {
    this->_createInfo.stageCount =
        static_cast<uint32_t>(this->_shaderStages.size());
    this->_createInfo.pStages = this->_shaderStages.data();
}

void GraphicsPipelineBuilder::_update_dynamic_states() {
    this->_dynamicState.dynamicStateCount =
        static_cast<uint32_t>(this->_dynamicStates.size());
    this->_dynamicState.pDynamicStates = this->_dynamicStates.data();
}

} // namespace vxn::vkutils
