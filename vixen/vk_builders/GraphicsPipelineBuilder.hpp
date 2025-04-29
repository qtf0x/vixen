/**
 * @file GraphicsPipelineBuilder.hpp
 * @author Vincent Marias <qtf0x@pm.me>
 * @brief Part of the VixEn rendering engine.
 *
 * @desc This is a builder class to ease the pain of creating Vulkan objects. To
 * use it, construct an instance, call any desired and all required setters,
 * then call the build method. If all goes well, this final call will perform
 * the object creation and return the handle provided by the Vulkan driver. Most
 * often, this is all done on one line. Destroying the builder object, usually
 * by letting it go out of scope, is safe at any point during this process.
 */

#pragma once

#include "../vk_types.hpp"
#include "ObjectManager.hpp"

#include <bitset>
#include <memory>    // for shared_ptr
#include <stdexcept> // for invalid_argument

namespace vxn::vkutils {

class GraphicsPipelineBuilder {
  public:
    explicit GraphicsPipelineBuilder(VkDevice device);

    /**
     * Builds the VkPipeline object by calling the appropriate driver
     * function. Checks for errors in object creation; throws if one occurs.
     * Will also throw if one of the required options isn't set, and error
     * message will describe which one was missed.
     */
    VkPipeline build();

    /**
     * Sets an allocator callback to be used for object creation and
     * destruction.
     */
    GraphicsPipelineBuilder& allocator(const VkAllocationCallbacks* allocator);

    /**
     * This object's lifetime will be managed by the specified object manager
     * (i.e., destruction will occur when the manager gets flushed).
     */
    GraphicsPipelineBuilder& managed_by(ObjectManager& manager);

    /* Create Info ---------------------------------------------------------- */

    GraphicsPipelineBuilder& flags(const VkPipelineCreateFlags flags);
    GraphicsPipelineBuilder& flag(const VkPipelineCreateFlagBits flag_bit);

    GraphicsPipelineBuilder& layout(const VkPipelineLayout layout);

    GraphicsPipelineBuilder& color_format(const VkFormat format);
    GraphicsPipelineBuilder& depth_format(const VkFormat format);
    GraphicsPipelineBuilder& stencil_format(const VkFormat format);

    GraphicsPipelineBuilder&
    shader_stage(const VkShaderStageFlagBits stage, const VkShaderModule module,
                 const std::string entryPoint = "main");

    GraphicsPipelineBuilder& dynamic_state(const VkDynamicState state);
    GraphicsPipelineBuilder&
    dynamic_states(const std::span<const VkDynamicState> states);

    GraphicsPipelineBuilder&
    primitive_topology(const VkPrimitiveTopology topology);

    GraphicsPipelineBuilder& static_viewport(const VkViewport viewport);
    GraphicsPipelineBuilder& static_scissor(const VkRect2D scissor);

    GraphicsPipelineBuilder& polygon_mode(const VkPolygonMode mode);
    GraphicsPipelineBuilder&
    culling(const VkCullModeFlags mode,
            const VkFrontFace face = VK_FRONT_FACE_COUNTER_CLOCKWISE);

    GraphicsPipelineBuilder&
    enable_multisampling(VkSampleCountFlagBits sampleCount);

    GraphicsPipelineBuilder& enable_sample_shading(float minFraction);

    GraphicsPipelineBuilder& enable_depth_test(const VkBool32 depthWriteEnable,
                                               const VkCompareOp op);

    GraphicsPipelineBuilder& disable_blending();
    GraphicsPipelineBuilder& enable_additive_blending();
    GraphicsPipelineBuilder& enable_alpha_blending();

  private:
    /** Logical device to use for creation/deletion of object */
    VkDevice _device = VK_NULL_HANDLE;

    const VkAllocationCallbacks* _allocator = nullptr;
    ObjectManager* _manager = nullptr;

    /** Used to track whether the three required options have been set. */
    std::bitset<9> _requiredOptions{false};

    /* ----------------- */
    /* Dynamic Rendering */
    /* ----------------- */

    VkFormat _colorAttachmentFormat = VK_FORMAT_UNDEFINED;

    VkPipelineRenderingCreateInfo _renderInfo = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO,
        .pNext = nullptr,

        .viewMask = 0,

        // can use multiple attachments for, e.g., deferred rendering
        .colorAttachmentCount = 0,
        .pColorAttachmentFormats = nullptr,

        .depthAttachmentFormat = VK_FORMAT_UNDEFINED,
        .stencilAttachmentFormat = VK_FORMAT_UNDEFINED,
    };

    /* ---------------------------- */
    /* Programmable Pipeline Stages */
    /* ---------------------------- */

    std::vector<VkPipelineShaderStageCreateInfo> _shaderStages;

    void _update_shader_stages();

    /* ------------------------------ */
    /* Fixed-Function Pipeline Stages */
    /* ------------------------------ */

    // Dynamic State
    // these config values will be ignored, and we're required to set them at
    // drawing time
    std::vector<VkDynamicState> _dynamicStates;

    void _update_dynamic_states();

    VkPipelineDynamicStateCreateInfo _dynamicState = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO,
        .pNext = nullptr,
        .flags = 0,

        .dynamicStateCount = 0,
        .pDynamicStates = nullptr,
    };

    // Vertex Input
    // describes the format of vertex data
    VkPipelineVertexInputStateCreateInfo _vertexInputState = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,
        .pNext = nullptr,
        .flags = 0,

        // Bindings: spacing between data and whether the data is per-vertex or
        // per-instance
        .vertexBindingDescriptionCount = 0,
        .pVertexBindingDescriptions = nullptr,

        // Attribute descriptions: types of attributes, which bindings to load
        // them from and at what offset
        .vertexAttributeDescriptionCount = 0,
        .pVertexAttributeDescriptions = nullptr,
    };

    // Input Assembly
    // describes what kind of geometry will be drawn
    VkPipelineInputAssemblyStateCreateInfo _inputAssemblyState = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
        .pNext = nullptr,
        .flags = 0,

        // every three vertices is a separate triangle
        .topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,

        // would allow splitting _STRIP topologies w/ special index 0xFFFF, etc.
        .primitiveRestartEnable = VK_FALSE,
    };

    // Tessellation
    VkPipelineTessellationStateCreateInfo _tessellationState = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_TESSELLATION_STATE_CREATE_INFO,
        .pNext = nullptr,
        .flags = 0,

        .patchControlPoints = 0,
    }; // VkPipelineTessellationStateCreateInfo

    // Viewports and Scissors
    // describes the region of the framebuffer output will be rendered to
    VkViewport _viewport = {
        // viewport is usually just the entire framebuffer
        .x = 0.f,      .y = 0.f,        .width = 0.f,
        .height = 0.f, .minDepth = 0.f, .maxDepth = 1.f,
    };

    VkRect2D _scissor = {
        .offset = {0, 0},
        .extent = {0, 0},
    };

    VkPipelineViewportStateCreateInfo _viewportState = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
        .pNext = nullptr,
        .flags = 0,

        // w/ dynamic state, we ~only~ need to set counts, actual setup would
        // occur at drawing time
        // note: some GPUs allow multiple viewports/scissors, so those members
        // accept arrays
        .viewportCount = 1,
        .pViewports = nullptr,
        .scissorCount = 1,
        .pScissors = nullptr,
    };

    // Rasterizer
    // creates fragments and performs depth testing, face culling, and the
    // scissor test
    VkPipelineRasterizationStateCreateInfo _rasterizationState = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
        .pNext = nullptr,
        .flags = 0,

        // would clamp fragments to near/far clip plane instead of discarding
        // them
        .depthClampEnable = VK_FALSE,

        // would disable the rasterizer stage entirely
        .rasterizerDiscardEnable = VK_FALSE,

        // fill polygon areas with fragments, as opposed to just edges or
        // vertices
        .polygonMode = VK_POLYGON_MODE_FILL,

        // which faces are fronts, which to cull
        .cullMode = VK_CULL_MODE_BACK_BIT,
        // had to flip y-axis in projection matrix, vertices drawn anticlockwise
        .frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE,

        // depth-biasing is built-in now!!
        .depthBiasEnable = VK_FALSE,
        .depthBiasConstantFactor = 0.f, // optional
        .depthBiasClamp = 0.f,          // optional
        .depthBiasSlopeFactor = 0.f,    // optional

        // thickness of lines in terms of fragments
        .lineWidth = 1.f,
    };

    // Multisampling
    // combines fragment shader results (colors) of multiple triangles that
    // rasterize to the same pixel
    // Note: Requires enabling a GPU feature
    VkPipelineMultisampleStateCreateInfo _multisampleState = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
        .pNext = nullptr,
        .flags = 0,

        .rasterizationSamples = VK_SAMPLE_COUNT_1_BIT,
        .sampleShadingEnable = VK_FALSE,
        // min fraction for sample-rate shading (closer to 1 is smoother)
        .minSampleShading = 0.f,
        .pSampleMask = nullptr,            // optional
        .alphaToCoverageEnable = VK_FALSE, // optional
        .alphaToOneEnable = VK_FALSE,      // optional
    };

    // Depth and Stencil Testing
    // if using a depth and/or stencil buffer, need to configure it here
    VkPipelineDepthStencilStateCreateInfo _depthStencilState = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO,
        .pNext = nullptr,
        .flags = 0,

        // compare fragments to contents of depth buffer
        .depthTestEnable = VK_FALSE,
        // update depth buffer contents after performing depth test
        .depthWriteEnable = VK_FALSE,

        // conventional depth test is VK_COMPARE_OP_LOWER (lower == closer)
        .depthCompareOp = VK_COMPARE_OP_NEVER,

        // would let you only keep a sub-range of the full [0, 1] depth range
        .depthBoundsTestEnable = VK_FALSE,

        .stencilTestEnable = VK_FALSE,
        .front = {}, // optional
        .back = {},  // optional

        // see depth bounds test above
        .minDepthBounds = 0.f, // optional
        .maxDepthBounds = 1.f, // optional
    };

    // Color Blending
    // determines how colors output by the fragment shader are combined with the
    // color already in the framebuffer (fragments map to the same pixel)

    // this one contains the configuration per-attachment
    VkPipelineColorBlendAttachmentState _colorBlendAttachment = {
        // pass fragment shader result through unmodified (overwrite)
        .blendEnable = VK_FALSE,

        // parameters for blend operation
        // (src factor * src color) <blend op> (dst factor * dst color)
        .srcColorBlendFactor = VK_BLEND_FACTOR_ONE,  // optional
        .dstColorBlendFactor = VK_BLEND_FACTOR_ZERO, // optional
        .colorBlendOp = VK_BLEND_OP_ADD,             // optional

        // parameters for alpha blend
        .srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE,  // optional
        .dstAlphaBlendFactor = VK_BLEND_FACTOR_ZERO, // optional
        .alphaBlendOp = VK_BLEND_OP_ADD,             // optional

        // regardless of whether blending is turned on, the final color is AND'd
        // with this color mask channel as a final step
        .colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
                          VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT,
    };

    // this one reference the entire AoS for all the attachments
    VkPipelineColorBlendStateCreateInfo _colorBlendState = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
        .pNext = nullptr,
        .flags = 0,

        // combine old + new color using bitwise op
        // Note: This automatically DISABLES blending!
        .logicOpEnable = VK_FALSE,
        .logicOp = VK_LOGIC_OP_COPY, // optional

        .attachmentCount = 1,
        .pAttachments = nullptr, // &this->_colorBlendAttachment in build

        // these constants can be accessed from the color blend attachment via
        // certain values of the VkBlendFactor enum (e.g.,
        // VK_BLEND_FACTOR_CONSTANT_COLOR)
        .blendConstants =
            {
                0.f, // R_c
                0.f, // G_c
                0.f, // B_c
                0.f, // A_c
            },
    }; // VkPipelineColorBLendStateCreateInfo

    /* ----------------- */
    /* The Full Pipeline */
    /* ----------------- */

    VkGraphicsPipelineCreateInfo _createInfo = {
        .sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
        .pNext = nullptr, // set to &this->_renderInfo in build
        .flags = 0,

        // programmable stages
        .stageCount = 0,
        .pStages = nullptr,

        // fixed-function stages
        .pVertexInputState = nullptr,   // &this->_vertexInputState in build
        .pInputAssemblyState = nullptr, // &this->_inputAssemblyState in build
        .pTessellationState = nullptr,  // &this->_tessellationState in build
        .pViewportState = nullptr,      // &this->_viewportState in build
        .pRasterizationState = nullptr, // &this->_rasterizationState in build
        .pMultisampleState = nullptr,   // &this->_multisampleState in build
        .pDepthStencilState = nullptr,  // &this->_depthStencilState in build
        .pColorBlendState = nullptr,    // &this->_colorBlendState in build
        .pDynamicState = nullptr,       // &this->_dynamicState in build

        // pipeline layout
        .layout = VK_NULL_HANDLE,

        // render passes / subpasses
        .renderPass = VK_NULL_HANDLE,
        .subpass = 0,

        // can create new pipeline as derivative of existing one
        .basePipelineHandle = VK_NULL_HANDLE,
        .basePipelineIndex = 0,
    }; // VkGraphicsPipelineCreateInfo
};

} // namespace vxn::vkutils
