#include "VulkanEngine.hpp"
#include "DescriptorWriter.hpp"
#include "Utils.hpp"
#include "vk_builders/BufferBuilder.hpp"
#include "vk_builders/ComputePipelineBuilder.hpp"
#include "vk_builders/DescriptorSetLayoutBuilder.hpp"
#include "vk_builders/GraphicsPipelineBuilder.hpp"
#include "vk_builders/ImageBuilder.hpp"
#include "vk_builders/ImageViewBuilder.hpp"
#include "vk_builders/PipelineLayoutBuilder.hpp"
#include "vk_builders/SamplerBuilder.hpp"
#include "vk_builders/ShaderModuleBuilder.hpp"
#include "vk_builders/TextureBuilder.hpp"
#include "vk_images.hpp"
#include "vk_initializers.hpp"

#define VMA_IMPLEMENTATION
#include <vk_mem_alloc.h>

#include <algorithm> // for clamp, max
#include <array>
#include <chrono>
#include <format>
#include <fstream>    // for ifstream
#include <functional> // for bind
#include <iomanip>
#include <iostream> // for cerr
#include <limits>   // for numeric_limits
#include <ranges>
#include <string>
#include <tuple>
#include <unordered_map>
#include <unordered_set>

#include <cassert>
#include <cmath>   // for floor, log2
#include <cstddef> // for byte
#include <cstring> // for memcpy

#define GLM_FORCE_RADIANS
// forces correct alignment requirements for most cases
#define GLM_FORCE_DEFAULT_ALIGNED_GENTYPES
// will use OpenGL range -1 to 1 otherwise
#define GLM_FORCE_DEPTH_ZERO_TO_ONE
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#define STB_IMAGE_IMPLEMENTATION
#include <stb/stb_image.h>

#define TINYOBJLOADER_IMPLEMENTATION
#include <tiny_obj_loader.h>

#include "ArcballCamera.hpp"
#include "FreeflyCamera.hpp"
#include "scene_graph/MeshNode.hpp"

#include <fastgltf/core.hpp>
#include <fastgltf/glm_element_traits.hpp>
#include <fastgltf/tools.hpp>

namespace vxn {

struct UniformBufferObject {
    alignas(16) glm::mat4 model;
    alignas(16) glm::mat4 view;
    alignas(16) glm::mat4 proj;
};

struct ComputePushConstants {
    alignas(16) glm::vec4 data1;
    alignas(16) glm::vec4 data2;
    alignas(16) glm::vec4 data3;
    alignas(16) glm::vec4 data4;
};

// struct VulkanEngine::ComputeEffect {
//     std::string name;
//
//     VkPipeline pipeline = VK_NULL_HANDLE;
//     VkPipelineLayout layout = VK_NULL_HANDLE;
//
//     ComputePushConstants data;
// };

static constexpr uint32_t WIDTH = 1366, HEIGHT = 768;
static const std::string VERTEX_SHADER_FILE =
                             "assets/shaders/colored_triangle.vert.spv",
                         FRAGMENT_SHADER_FILE =
                             "assets/shaders/tex_image.frag.spv",
                         COMPUTE_GRADIENT_1_SHADER_FILE =
                             "assets/shaders/gradient_y.comp.spv",
                         COMPUTE_GRADIENT_2_SHADER_FILE =
                             "assets/shaders/gradient_x.comp.spv",
                         MESH_VTX_SHADER_FILE =
                             "assets/shaders/colored_triangle_mesh.vert.spv",
                         TEXTURE_IMAGE_FILE = "assets/textures/viking_room.png",
                         MODEL_OBJ_FILE = "assets/models/viking_room.obj";

// required validation layers and extensions that must be supported
static const std::vector<const char*> validationLayers = {
    "VK_LAYER_KHRONOS_validation",
};
static const std::vector<const char*> deviceExtensions = {
    // version 1.0
    VK_KHR_SWAPCHAIN_EXTENSION_NAME,
    "VK_EXT_extended_dynamic_state3", // for rasterization sample count

    // version 1.2
    //"VK_KHR_buffer_device_address",
    //"VK_EXT_descriptor_indexing",

    // version 1.3
    //"VK_KHR_dynamic_rendering",
    //"VK_KHR_synchronization2",
};

#ifdef NDEBUG
#define ENABLE_VALIDATION_LAYERS 0
#else
#define ENABLE_VALIDATION_LAYERS 1
#endif

VulkanEngine::VulkanEngine() {
    this->initWindow();
    this->initVulkan();
    this->initCamera();
}

VulkanEngine::~VulkanEngine() { this->cleanup(); }

void VulkanEngine::run(void) { this->mainLoop(); }

uint32_t VulkanEngine::get_current_frame() const {
    return this->frameCounter % VulkanEngine::MAX_FRAMES_IN_FLIGHT;
}

void VulkanEngine::immediate_submit(
    const vkutils::CommandType type,
    std::function<void(VkCommandBuffer)>&& recordCommands) {
    /* -- Allocate Temporary Command Buffer -- */

    VkCommandPool commandPool = VK_NULL_HANDLE;
    VkQueue submitQueue = VK_NULL_HANDLE;
    switch (type) {
    case vkutils::CommandType::GRAPHICS_CMD:
        commandPool = this->_immGraphicsCommandPool;
        submitQueue = this->graphicsQueue;
        break;
    case vkutils::CommandType::TRANSFER_CMD:
        commandPool = this->_immTransferCommandPool;
        submitQueue = this->transferQueue;
        break;
    default:
        throw std::runtime_error(
            "invalid command type for immediate command submission!");
    }

    const auto allocInfo =
        vxn::vkutils::command_buffer_allocate_info(commandPool);

    VkCommandBuffer commandBuffer = VK_NULL_HANDLE;
    vkAllocateCommandBuffers(this->logicalDevice, &allocInfo, &commandBuffer);

    /* -- Record User Commands -- */

    const auto beginInfo = vxn::vkutils::command_buffer_begin_info(
        VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT);

    vkBeginCommandBuffer(commandBuffer, &beginInfo);
    recordCommands(commandBuffer);
    vkEndCommandBuffer(commandBuffer);

    /* -- Submit the Command Buffer -- */

    const std::array<VkCommandBufferSubmitInfo, 1> cmdInfo = {
        vxn::vkutils::command_buffer_submit_info(commandBuffer)};
    const auto submitInfo = vxn::vkutils::submit_info({}, cmdInfo, {});

    if (vkResetFences(this->logicalDevice, 1, &this->_immFence) != VK_SUCCESS) {
        throw std::runtime_error(
            "failed to reset fence for immediate command submission!");
    }

    // submit command buffer to appropriate queue and block on its execution
    if (vkQueueSubmit2(submitQueue, 1, &submitInfo, this->_immFence) !=
        VK_SUCCESS) {
        throw std::runtime_error("failed to submit immediate commands!");
    }

    if (vkWaitForFences(this->logicalDevice, 1, &this->_immFence, VK_TRUE,
                        std::numeric_limits<uint64_t>::max()) != VK_SUCCESS) {
        throw std::runtime_error(
            "failed to wait for fence on immediate command execution!");
    }

    vkFreeCommandBuffers(this->logicalDevice, commandPool, 1, &commandBuffer);
}

vkutils::GPUMeshBuffers
VulkanEngine::upload_mesh(const std::span<const uint32_t> indices,
                          const std::span<const vkutils::Vertex> vertices) {
    vkutils::GPUMeshBuffers mesh{};

    /* -- Create index buffer -- */

    const VkDeviceSize idxBufferSize = indices.size() * sizeof(indices[0]);

    mesh.indexBuffer = vkutils::BufferBuilder(this->allocator)
                           .size(idxBufferSize)
                           .usage(VK_BUFFER_USAGE_INDEX_BUFFER_BIT |
                                  VK_BUFFER_USAGE_TRANSFER_DST_BIT)
                           .alloc_flags(VMA_ALLOCATION_CREATE_MAPPED_BIT)
                           .managed_by(this->_globalObjects)
                           .build();

    /* -- Create vertex buffer -- */

    const VkDeviceSize vtxBufferSize = vertices.size() * sizeof(vertices[0]);

    mesh.vertexBuffer = vkutils::BufferBuilder(this->allocator)
                            .size(vtxBufferSize)
                            // using SSBO to do vertex pulling
                            .usage(VK_BUFFER_USAGE_STORAGE_BUFFER_BIT |
                                   VK_BUFFER_USAGE_TRANSFER_DST_BIT |
                                   VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT)
                            .memory_usage(VMA_MEMORY_USAGE_GPU_ONLY)
                            .managed_by(this->_globalObjects)
                            .build();

    // grab device address
    mesh.vertexBufferAddress =
        mesh.vertexBuffer.get_device_address(this->logicalDevice);

    /* -- Copy to staging buffer and upload -- */

    const vkutils::AllocatedBuffer stagingBuffer =
        vkutils::BufferBuilder(this->allocator)
            .size(vtxBufferSize + idxBufferSize)
            .usage(VK_BUFFER_USAGE_TRANSFER_SRC_BIT)
            .alloc_flags(VMA_ALLOCATION_CREATE_MAPPED_BIT)
            .memory_usage(VMA_MEMORY_USAGE_CPU_ONLY)
            .build();

    auto data = stagingBuffer.allocationInfo.pMappedData;

    // copy both vtx + idx into one staging buffer
    memcpy(data, vertices.data(), vtxBufferSize);
    memcpy(reinterpret_cast<char*>(data) +
               static_cast<std::size_t>(vtxBufferSize),
           indices.data(), idxBufferSize);
    VK_CHECK(vmaFlushAllocation(this->allocator, stagingBuffer.allocation,
                                stagingBuffer.allocationInfo.offset,
                                stagingBuffer.allocationInfo.size));

    // TODO: Mesh uploads should probably happen on a background thread
    this->immediate_submit(
        vkutils::CommandType::TRANSFER_CMD, [&](VkCommandBuffer commandBuffer) {
            VkBufferCopy copyRegion = {
                .size = vtxBufferSize,
            };

            vkCmdCopyBuffer(commandBuffer, stagingBuffer.buffer,
                            mesh.vertexBuffer.buffer, 1, &copyRegion);

            copyRegion.size = idxBufferSize;
            copyRegion.srcOffset = vtxBufferSize;

            vkCmdCopyBuffer(commandBuffer, stagingBuffer.buffer,
                            mesh.indexBuffer.buffer, 1, &copyRegion);
        });

    // immediate submit blocks; safe to destroy staging buffer
    vmaDestroyBuffer(this->allocator, stagingBuffer.buffer,
                     stagingBuffer.allocation);

    return mesh;
}

auto VulkanEngine::uploadMaterial(
    const vkutils::MaterialPass passType,
    const GLTFMetallicRoughness::Resources& resources,
    vkutils::DescriptorAllocatorGrowable& descriptorAllocator)
    -> vkutils::MaterialInstance {
    // resources.emissiveImage =
    //     this->_environmentMaps.at(this->_selectedHDRi)
    //         .radiance;
    return this->_metalRoughMaterial.create_material(
        this->logicalDevice, passType, resources, descriptorAllocator);
}

VkDevice VulkanEngine::get_logical_device() const {
    return this->logicalDevice;
}

VkPhysicalDevice VulkanEngine::get_physical_device() const {
    return this->physicalDevice;
}

auto VulkanEngine::getErrorTexture() const -> vkutils::AllocatedImage {
    return this->_errorTexture;
}

auto VulkanEngine::getDefaultTexture() const -> vkutils::AllocatedImage {
    return this->_defaultTextureWhite;
}

auto VulkanEngine::getDefaultEmissiveTexture() const
    -> vkutils::AllocatedImage {
    return this->_defaultTextureBlack;
}

auto VulkanEngine::getDefaultSampler() const -> VkSampler {
    return this->_defaultSamplerLinear;
}

auto VulkanEngine::getGlobalAllocator() const -> VmaAllocator {
    return this->allocator;
}

auto VulkanEngine::getQueueFamilies() const -> vkutils::QueueFamilyIndices {
    return this->queueFamilies;
}

vkutils::ObjectManager& VulkanEngine::get_global_manager() {
    return this->_globalObjects;
}

VkDescriptorSetLayout VulkanEngine::get_scene_layout() const {
    return this->_gpuSceneDataDescriptorLayout;
}

vkutils::AllocatedImage VulkanEngine::getColorAttachment() const {
    return this->multisampledColorAttachments.at(this->msaaSamples);
}

vkutils::AllocatedImage VulkanEngine::getDepthAttachment() const {
    return this->multisampledDepthAttachments.at(this->msaaSamples);
}

VkSampleCountFlagBits VulkanEngine::getMsaaSamples() const {
    return this->msaaSamples;
}

f32 VulkanEngine::getSampleShadingMinFrac() const {
    return this->sampleShadingMinFrac;
}

void VulkanEngine::_update_scene() {
    // start the clock!
    const auto startTime = std::chrono::system_clock::now();

    // update model transforms for all meshes
    this->_mainDrawList.opaqueSurfaces.clear();
    this->_mainDrawList.transparentSurfaces.clear();
    this->_currentScene->draw(
        glm::scale(glm::mat4(1.f), glm::vec3(this->_modelScale)),
        this->_mainDrawList);

    // for (const auto& node : this->_loadedNodes | std::views::values) {
    //     node->draw(glm::scale(glm::mat4(1.f), glm::vec3(this->_modelScale)),
    //                this->_mainDrawList);
    // }

    // update scene data
    const auto cam = dynamic_cast<FreeflyCamera*>(this->_camera);
    cam->setProjectionType(this->_cameraProjection);
    cam->update();

    this->_sceneDataUBO.view = this->_camera->getViewTransform();
    this->_sceneDataUBO.proj = this->_camera->getProjTransform(
        this->_viewportExt.width, this->_viewportExt.height);

    // this->_sceneDataUBO.proj = glm::perspectiveRH_ZO(
    //     glm::radians(45.f),
    //     this->swapChainExtent.width /
    //         static_cast<float>(this->swapChainExtent.height),
    //     1e4f, 1e-1f);
    // this->_sceneDataUBO.proj[1][1] *= -1;

    this->_sceneDataUBO.viewProj =
        this->_sceneDataUBO.proj * this->_sceneDataUBO.view;

    // some default lighting parameters
    // this->_sceneDataUBO.ambientColor = glm::vec4(.1f);
    // this->_sceneDataUBO.sunlightColor = glm::vec4(1.f);
    // this->_sceneDataUBO.sunlightDirection = glm::vec4(0.f, 1.f, 0.5f, 1.f);

    const auto rot = glm::toMat4(
        glm::angleAxis(this->frameCounter * (1E-3f * glm::tau<float>()),
                       glm::vec3{0.f, 1.f, 0.f}));

    this->_sceneDataUBO.lightPositions[0] =
        rot * glm::vec4{0.2f, 1.5f, 0.2f, 1.f};
    this->_sceneDataUBO.lightPositions[1] =
        rot * glm::vec4{-0.2f, 1.5f, 0.2f, 1.f};
    this->_sceneDataUBO.lightPositions[2] =
        rot * glm::vec4{0.2f, 1.5f, -0.2f, 1.f};
    this->_sceneDataUBO.lightPositions[3] =
        rot * glm::vec4{-0.2f, 1.5f, -0.2f, 1.f};

    this->_sceneDataUBO.lightColors[0] = {1.f, 1.f, 1.f, 1.f};
    this->_sceneDataUBO.lightColors[1] = {1.f, 1.f, 1.f, 1.f};
    this->_sceneDataUBO.lightColors[2] = {1.f, 1.f, 1.f, 1.f};
    this->_sceneDataUBO.lightColors[3] = {1.f, 1.f, 1.f, 1.f};

    this->_sceneDataUBO.camPos = glm::vec4(this->_camera->getPosition(), 1.f);

    // stop the clock!
    const auto endTime = std::chrono::system_clock::now();

    const auto elapsedMicroS =
        std::chrono::duration_cast<std::chrono::microseconds>(endTime -
                                                              startTime);
    this->_engineStats.sceneUpdateTime = elapsedMicroS.count() / 1'000.0;
}

void VulkanEngine::initWindow(void) {
    glfwInit(); // initializes the library (big suprise)

    glfwWindowHint(GLFW_CLIENT_API,
                   GLFW_NO_API); // don't create OpenGL context

    this->window = glfwCreateWindow(WIDTH, HEIGHT, "Kit Editor (ViXEn 1.0)",
                                    nullptr, nullptr);

    // this->_globalObjects->register_deletor(
    //     std::bind(glfwDestroyWindow, this->window));

    // window resize callback (user pointer is arbitrary user data)
    glfwSetWindowUserPointer(this->window, this);
    glfwSetFramebufferSizeCallback(this->window,
                                   this->framebufferResizeCallback);
    glfwSetScrollCallback(this->window, this->mouseScrollCallback);
    glfwSetMouseButtonCallback(this->window, this->mouseButtonCallback);
    glfwSetCursorPosCallback(this->window, this->mouseMoveCallback);
    glfwSetKeyCallback(this->window, this->keyCallback);
}

void VulkanEngine::initVulkan(void) {
    this->createInstance();
    this->setupDebugMessenger();
    this->createSurface();
    this->pickPhysicalDevice();
    this->createLogicalDevice();
    this->createMemoryAllocator();

    this->createCommandPools();
    this->createCommandBuffers();
    this->createSyncObjects();

    this->createSwapChain();
    this->_createRenderAttachments();
    this->_calculateInternalResolution();

    // this->createTextureImage();
    // this->createTextureImageView();
    // this->createTextureSampler();

    this->_init_default_data();

    this->initDescriptors();
    this->_initPipelines();
    this->_init_imgui();
    // this->createImageViews();
    // this->createRenderPass();
    // this->createDescriptorSetLayout();
    // this->createGraphicsPipeline();
    // this->createColorResources();
    // this->createDepthResources();
    // this->createFramebuffers();
    // this->createVertexBuffer();
    this->createIndexBuffer();
    // this->createUniformBuffers();
    // this->createDescriptorPool();
    // this->createDescriptorSets();

    // this->loadModel();
    // this->_loadEnvironmentMap(this->_selectedHDRi);
}

void VulkanEngine::initDescriptors() {
    /* -- Set up Global Allocator -- */

    constexpr vkutils::DescriptorAllocatorGrowable::PoolSizeRatio sizes[] = {
        {VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 1.f},
        {VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1.f},
    };

    this->_globalDescriptorAllocator.init(this->logicalDevice, 10, sizes,
                                          this->_globalObjects);

    // descriptor set layout for our compute draw
    // this->_stagingImageDescriptorSetLayout =
    //     vkutils::DescriptorSetLayoutBuilder(this->logicalDevice)
    //         .add_binding(0, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,
    //                      VK_SHADER_STAGE_COMPUTE_BIT)
    //         .managed_by(this->_globalObjects)
    //         .build();

    // descriptor set layout for our mesh
    this->_meshDescriptorSetLayout =
        vkutils::DescriptorSetLayoutBuilder(this->logicalDevice)
            // .add_binding(0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
            //              VK_SHADER_STAGE_FRAGMENT_BIT)
            .managed_by(this->_globalObjects)
            .build();

    // descriptor set layout for scene data UBO
    this->_gpuSceneDataDescriptorLayout =
        vkutils::DescriptorSetLayoutBuilder(this->logicalDevice)
            .add_binding(0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER)
            .add_binding(1, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE) // irradianceMap
            .add_binding(2, VK_DESCRIPTOR_TYPE_SAMPLER)
            .add_binding(3, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE) // specularMap
            .add_binding(4, VK_DESCRIPTOR_TYPE_SAMPLER)
            .add_binding(5, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE) // brdfMap
            .add_binding(6, VK_DESCRIPTOR_TYPE_SAMPLER)
            .managed_by(this->_globalObjects)
            .build();

    // descriptor set layout for sampling from a single texture image
    this->_singleImageDescriptorLayout =
        vkutils::DescriptorSetLayoutBuilder(this->logicalDevice)
            .add_binding(0, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,
                         VK_SHADER_STAGE_FRAGMENT_BIT)
            .add_binding(1, VK_DESCRIPTOR_TYPE_SAMPLER,
                         VK_SHADER_STAGE_FRAGMENT_BIT)
            .managed_by(this->_globalObjects)
            .build();

    /* -- Initialize Descriptor Pools -- */

    for (std::size_t i = 0; i < MAX_FRAMES_IN_FLIGHT; ++i) {
        constexpr vkutils::DescriptorAllocatorGrowable::PoolSizeRatio
            poolSizes[] = {
                {VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 3},
                {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 3},
                {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 3},
                {VK_DESCRIPTOR_TYPE_SAMPLER, 4},
                {VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 4},
            };

        // makes a copy of poolSizes array elements
        this->frameDescriptors.at(i).init(this->logicalDevice, 1'000, poolSizes,
                                          this->_globalObjects);
    }

    // this->_stagingImageDescriptorSet =
    //     this->_globalDescriptorAllocator.allocate(
    //         this->_stagingImageDescriptorSetLayout);

    // for (auto& ds : this->descriptorSets) {
    //     ds = this->_globalDescriptorAllocator.allocate(
    //         this->_meshDescriptorSetLayout);
    // }

    /* -- Configure Descriptor Sets -- */

    // this->_configureDescriptors();

    // vkutils::DescriptorWriter writer;
    //
    // writer.write_image(0, this->stagingImage.imageView, VK_NULL_HANDLE,
    //                    VK_IMAGE_LAYOUT_GENERAL,
    //                    VK_DESCRIPTOR_TYPE_STORAGE_IMAGE);
    // writer.update_set(this->logicalDevice, this->_stagingImageDescriptorSet);
}

void VulkanEngine::_init_default_data() {
    // const auto meshes = SceneLoader::load_gltf_from_file(
    //     "assets/models/Duck.glb",
    //     [this](const std::span<const uint32_t> indices,
    //            const std::span<const vkutils::Vertex> vertices)
    //         -> vkutils::GPUMeshBuffers {
    //         return this->upload_mesh(indices, vertices);
    //     });
    //
    // if (!meshes.has_value()) {
    //     throw std::runtime_error("Failed to load glTF meshes!");
    // }
    //
    // this->_testMeshes = meshes.value();

    // create default textures
    auto builder =
        vkutils::TextureBuilder(
            this->logicalDevice, this->physicalDevice, this->allocator,
            [this]<typename T0, typename T1>(T0&& type, T1&& cmdBuffer) {
                this->immediate_submit(std::forward<T0>(type),
                                       std::forward<T1>(cmdBuffer));
            },
            this->queueFamilies)
            .managed_by(this->_globalObjects);

    this->_defaultTextureWhite = builder.solid_color(glm::vec4(1.f)).build();

    this->_defaultTextureGray =
        builder.solid_color({0.67f, 0.67f, 0.67f, 1.f}).build();

    this->_defaultTextureBlack =
        builder.solid_color({0.f, 0.f, 0.f, 1.f}).build();

    this->_errorTexture = builder.pattern_checkerboard().build();

    // create default samplers
    this->_defaultSamplerNearest =
        vkutils::SamplerBuilder(this->logicalDevice, this->physicalDevice)
            .filters(VK_FILTER_NEAREST, VK_FILTER_NEAREST)
            .mipmap_nearest()
            .managed_by(this->_globalObjects)
            .build();

    this->_defaultSamplerLinear =
        vkutils::SamplerBuilder(this->logicalDevice, this->physicalDevice)
            .filters(VK_FILTER_LINEAR, VK_FILTER_LINEAR)
            .mipmap_linear()
            .managed_by(this->_globalObjects)
            .build();

    // load cube
    this->_loadObj("assets/models/cube.obj");

    /* -- Create default material -- */
    // {
    //     GLTFMetallicRoughness::Resources matResources = {
    //         // default the descriptors
    //         .colorImage = this->_defaultTextureWhite,
    //         .colorSampler = this->_defaultSamplerLinear,
    //         .metalRoughImage = this->_defaultTextureWhite,
    //         .metalRoughSampler = this->_defaultSamplerLinear,
    //     };
    //
    //     // create UBO for material constants
    //     const auto [buffer, allocation, allocationInfo] =
    //         vkutils::BufferBuilder(this->allocator)
    //             .size(sizeof(GLTFMetallicRoughness::ConstantsUBO))
    //             .usage(VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT)
    //             .memory_usage(VMA_MEMORY_USAGE_CPU_TO_GPU)
    //             .alloc_flags(VMA_ALLOCATION_CREATE_MAPPED_BIT)
    //             .managed_by(this->_globalObjects)
    //             .build();
    //
    //     // write defaults to buffer
    //     const auto bufferData =
    //         static_cast<GLTFMetallicRoughness::ConstantsUBO*>(
    //             allocationInfo.pMappedData);
    //     bufferData->colorFactors = glm::vec4{1.f, 1.f, 1.f, 1.f};
    //     bufferData->metalRoughFactors = {1.f, 0.f, 5.f, 0.f};
    //
    //     vmaFlushAllocation(this->allocator, allocation,
    //     allocationInfo.offset,
    //                        allocationInfo.size);
    //
    //     // wire buffer to material
    //     matResources.uniformBuffer = buffer;
    //     matResources.uniformBufferOffset = 0;
    //
    //     this->_defaultMaterial = this->_metalRoughMaterial.create_material(
    //         this->logicalDevice, vkutils::MaterialPass::OPAQUE, matResources,
    //         this->_globalDescriptorAllocator);
    // }
}

void VulkanEngine::_configureDescriptors() {
    std::vector<VkWriteDescriptorSet> writes;

    // single staging image for compute draw
    VkDescriptorImageInfo imageInfo{};
    imageInfo = {
        .sampler = VK_NULL_HANDLE,
        .imageView = this->stagingImage.imageView,
        .imageLayout = VK_IMAGE_LAYOUT_GENERAL,
    };

    writes.push_back({
        .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,

        .dstSet = this->_stagingImageDescriptorSet,
        .dstBinding = 0,

        .descriptorCount = 1,
        .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,

        .pImageInfo = &imageInfo,
    });

    // texture samplers for mesh draw
    const VkDescriptorImageInfo textureInfo = {
        .sampler = this->textureSampler,
        .imageView = this->textureImage.imageView,
        .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
    };

    for (const auto ds : this->descriptorSets) {
        // create combined image sampler by binding sampler to actual image
        // view - specifies configurations for descriptors
        writes.push_back({
            .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,

            .dstSet = ds,
            .dstBinding = 0,

            .descriptorCount = 1,
            .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,

            .pImageInfo = &textureInfo,
        });
    }

    vkUpdateDescriptorSets(this->logicalDevice,
                           static_cast<uint32_t>(writes.size()), writes.data(),
                           0, nullptr);
}

void VulkanEngine::_calculateInternalResolution() {
    // choose smaller res between swapchain image and back buffer
    // ceiling is to avoid hitting 0 until the window actually gets that small
    this->_drawExtent.width = std::ceil(
        std::min(this->_viewportExt.width, this->stagingImage.extent.width) *
        this->_renderScale);
    this->_drawExtent.height = std::ceil(
        std::min(this->_viewportExt.height, this->stagingImage.extent.height) *
        this->_renderScale);
}

void VulkanEngine::_initPipelines() {
    // COMPUTE PIPELINES
    // this->_initBackgroundPipelines();

    // GRAPHICS PIPELINES
    // this->_initMeshPipeline();
    this->_initGridPipeline();
    this->_metalRoughMaterial.build_pipelines(this);
    this->_initHDRPipelines();
    this->_initSkyboxPipeline();
}

// void VulkanEngine::_initBackgroundPipelines() {
//     /* -- Pipeline Layout -- */
//
//     VkPushConstantRange pushConstant{};
//     pushConstant = {
//         .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT,
//         .size = sizeof(ComputePushConstants),
//     };
//
//     const auto sharedLayout =
//         vkutils::PipelineLayoutBuilder(this->logicalDevice)
//             .descriptor_set_layout(this->_stagingImageDescriptorSetLayout)
//             .push_constant_range(pushConstant)
//             .managed_by(this->_globalObjects)
//             .build();
//
//     /* -- Shader Modules -- */
//
//     const auto gradientShader1 =
//         vkutils::ShaderModuleBuilder(this->logicalDevice,
//                                      COMPUTE_GRADIENT_1_SHADER_FILE)
//             .build();
//
//     const auto gradientShader2 =
//         vkutils::ShaderModuleBuilder(this->logicalDevice,
//                                      COMPUTE_GRADIENT_2_SHADER_FILE)
//             .build();
//
//     /* -- Compute Pipelines -- */
//
//     this->_backgroundEffects.push_back({
//         .name = "gradient1",
//         .pipeline = vkutils::ComputePipelineBuilder(
//                         this->logicalDevice, gradientShader1, sharedLayout)
//                         .managed_by(this->_globalObjects)
//                         .build(),
//         .layout = sharedLayout,
//         .data = {{1, 0, 0, 1}, {0, 0, 1, 1}},
//     });
//
//     this->_backgroundEffects.push_back({
//         .name = "gradient2",
//         .pipeline = vxn::vkutils::ComputePipelineBuilder(
//                         this->logicalDevice, gradientShader2, sharedLayout)
//                         .managed_by(this->_globalObjects)
//                         .build(),
//         .layout = sharedLayout,
//         .data = {{1, 0, 0, 1}, {0, 0, 1, 1}},
//     });
//
//     // safe to destroy shader modules immediately after pipeline creation
//     vkDestroyShaderModule(this->logicalDevice, gradientShader2, nullptr);
//     vkDestroyShaderModule(this->logicalDevice, gradientShader1, nullptr);
// } // VulkanEngine::_initBackgroundPipelines

void VulkanEngine::_initMeshPipeline() {
    /* -- Pipeline Layout -- */

    this->_meshPipelineLayout =
        vkutils::PipelineLayoutBuilder(this->logicalDevice)
            // .descriptor_set_layout(this->_meshDescriptorSetLayout)
            .descriptor_set_layout(this->_singleImageDescriptorLayout)
            .push_constant(VK_SHADER_STAGE_VERTEX_BIT |
                               VK_SHADER_STAGE_FRAGMENT_BIT,
                           sizeof(vkutils::GPUDrawPushConstants))
            .managed_by(this->_globalObjects)
            .build();

    /* -- Shader Modules -- */

    const auto vertexShader =
        vkutils::ShaderModuleBuilder(this->logicalDevice, MESH_VTX_SHADER_FILE)
            .build();

    const auto fragmentShader =
        vkutils::ShaderModuleBuilder(this->logicalDevice, FRAGMENT_SHADER_FILE)
            .build();

    /* -- Graphics Pipeline -- */

    this->_meshPipeline =
        vkutils::GraphicsPipelineBuilder(this->logicalDevice)
            .layout(this->_meshPipelineLayout)
            .shader_stage(VK_SHADER_STAGE_VERTEX_BIT, vertexShader)
            .shader_stage(VK_SHADER_STAGE_FRAGMENT_BIT, fragmentShader)
            .dynamic_state(VK_DYNAMIC_STATE_VIEWPORT)
            .dynamic_state(VK_DYNAMIC_STATE_SCISSOR)
            .color_format(this->getColorAttachment().format)
            .depth_format(this->getDepthAttachment().format)
            .enable_depth_test(VK_TRUE, VK_COMPARE_OP_GREATER_OR_EQUAL)
            .enable_alpha_blending()
            .managed_by(this->_globalObjects)
            .build();

    vkDestroyShaderModule(this->logicalDevice, fragmentShader, nullptr);
    vkDestroyShaderModule(this->logicalDevice, vertexShader, nullptr);
} // VulkanEngine::_initMeshPipeline

void VulkanEngine::_initGridPipeline() {
    /* -- Pipeline Layout -- */

    this->_gridPipelineLayout =
        vkutils::PipelineLayoutBuilder(this->logicalDevice)
            // .descriptor_set_layout(this->_meshDescriptorSetLayout)
            .push_constant(VK_SHADER_STAGE_VERTEX_BIT |
                               VK_SHADER_STAGE_FRAGMENT_BIT,
                           sizeof(vkutils::GridPushConstants))
            .managed_by(this->_globalObjects)
            .build();

    /* -- Shader Modules -- */

    const auto vertexShader =
        vkutils::ShaderModuleBuilder(this->logicalDevice,
                                     "assets/shaders/infinite_grid.vert.spv")
            .build();

    const auto fragmentShader =
        vkutils::ShaderModuleBuilder(this->logicalDevice,
                                     "assets/shaders/infinite_grid.frag.spv")
            .build();

    /* -- Graphics Pipeline -- */

    this->_gridPipeline =
        vkutils::GraphicsPipelineBuilder(this->logicalDevice)
            .layout(this->_gridPipelineLayout)
            .shader_stage(VK_SHADER_STAGE_VERTEX_BIT, vertexShader)
            .shader_stage(VK_SHADER_STAGE_FRAGMENT_BIT, fragmentShader)
            .dynamic_state(VK_DYNAMIC_STATE_VIEWPORT)
            .dynamic_state(VK_DYNAMIC_STATE_SCISSOR)
            .dynamic_state(VK_DYNAMIC_STATE_RASTERIZATION_SAMPLES_EXT)
            .color_format(this->getColorAttachment().format)
            .depth_format(this->getDepthAttachment().format)
            .enable_depth_test(VK_TRUE, VK_COMPARE_OP_GREATER_OR_EQUAL)
            .enable_alpha_blending()
            .managed_by(this->_globalObjects)
            .build();

    vkDestroyShaderModule(this->logicalDevice, fragmentShader, nullptr);
    vkDestroyShaderModule(this->logicalDevice, vertexShader, nullptr);
}

void VulkanEngine::_initHDRPipelines() {
    /* -- Descriptors -- */

    this->_descriptorLayoutHDRCubemap =
        vkutils::DescriptorSetLayoutBuilder(this->logicalDevice)
            .add_binding(0, VK_DESCRIPTOR_TYPE_SAMPLER,
                         VK_SHADER_STAGE_COMPUTE_BIT)
            .add_binding(1, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,
                         VK_SHADER_STAGE_COMPUTE_BIT)
            .add_binding(2, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,
                         VK_SHADER_STAGE_COMPUTE_BIT)
            .managed_by(this->_globalObjects)
            .build();

    this->_descriptorSetHDRCubemap = this->_globalDescriptorAllocator.allocate(
        this->_descriptorLayoutHDRCubemap);

    {
        vkutils::DescriptorWriter writer;
        writer.write_image(0, VK_NULL_HANDLE, this->_defaultSamplerLinear,
                           VK_IMAGE_LAYOUT_UNDEFINED,
                           VK_DESCRIPTOR_TYPE_SAMPLER);
        // bindings 1, 2 will be a different every time; see _loadEnvironmentMap
        writer.update_set(this->logicalDevice, this->_descriptorSetHDRCubemap);
    }

    this->_HDRSpecularBrdfLayout =
        vkutils::DescriptorSetLayoutBuilder(this->logicalDevice)
            .add_binding(0, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,
                         VK_SHADER_STAGE_COMPUTE_BIT)
            .managed_by(this->_globalObjects)
            .build();
    this->_HDRSpecularBrdfSet =
        this->_globalDescriptorAllocator.allocate(this->_HDRSpecularBrdfLayout);

    /* -- Pipeline layouts -- */

    this->_pipelineHDRCubemap.layout =
        this->_pipelineIrradianceConvolution.layout =
            vkutils::PipelineLayoutBuilder(this->logicalDevice)
                .descriptor_set_layout(this->_descriptorLayoutHDRCubemap)
                .managed_by(this->_globalObjects)
                .build();

    this->_HDRSpecularRoughnessPL.layout =
        vkutils::PipelineLayoutBuilder(this->logicalDevice)
            .descriptor_set_layout(this->_descriptorLayoutHDRCubemap)
            .push_constant(VK_SHADER_STAGE_COMPUTE_BIT, sizeof(f32))
            .managed_by(this->_globalObjects)
            .build();

    this->_HDRSpecularBrdfPL.layout =
        vkutils::PipelineLayoutBuilder(this->logicalDevice)
            .descriptor_set_layout(this->_HDRSpecularBrdfLayout)
            .managed_by(this->_globalObjects)
            .build();

    const auto cubeConvertShader =
        vkutils::ShaderModuleBuilder(this->logicalDevice)
            .spirvLoc("assets/shaders/hdr2cube.comp.spv")
            .build();
    const auto irradianceConvolutionShader =
        vkutils::ShaderModuleBuilder(this->logicalDevice)
            .spirvLoc("assets/shaders/precompute_irradiance.comp.spv")
            .build();
    const auto prefilterRoughnessShader =
        vkutils::ShaderModuleBuilder(this->logicalDevice)
            .spirvLoc("assets/shaders/prefilter_roughness.comp.spv")
            .build();
    const auto genBrdfLutShader =
        vkutils::ShaderModuleBuilder(this->logicalDevice)
            .spirvLoc("assets/shaders/brdf_lut.comp.spv")
            .build();

    /* -- Compute Pipelines -- */

    // spherical -> cubemap conversion
    this->_pipelineHDRCubemap.pipeline =
        vkutils::ComputePipelineBuilder(this->logicalDevice, cubeConvertShader,
                                        this->_pipelineHDRCubemap.layout)
            .managed_by(this->_globalObjects)
            .build();

    // precompute diffuse irradiance convolution
    this->_pipelineIrradianceConvolution.pipeline =
        vkutils::ComputePipelineBuilder(this->logicalDevice,
                                        irradianceConvolutionShader,
                                        this->_pipelineHDRCubemap.layout)
            .managed_by(this->_globalObjects)
            .build();

    // prefilter specular maps with varying roughness levels stored as mips
    this->_HDRSpecularRoughnessPL.pipeline =
        vkutils::ComputePipelineBuilder(this->logicalDevice,
                                        prefilterRoughnessShader,
                                        this->_HDRSpecularRoughnessPL.layout)
            .managed_by(this->_globalObjects)
            .build();

    // generate specular BRDF 2D LUT
    this->_HDRSpecularBrdfPL.pipeline =
        vkutils::ComputePipelineBuilder(this->logicalDevice, genBrdfLutShader,
                                        this->_HDRSpecularBrdfPL.layout)
            .managed_by(this->_globalObjects)
            .build();

    vkDestroyShaderModule(this->logicalDevice, cubeConvertShader, nullptr);
    vkDestroyShaderModule(this->logicalDevice, irradianceConvolutionShader,
                          nullptr);
    vkDestroyShaderModule(this->logicalDevice, prefilterRoughnessShader,
                          nullptr);
    vkDestroyShaderModule(this->logicalDevice, genBrdfLutShader, nullptr);
} // VulkanEngine::_initHRPipelines()

void VulkanEngine::_initSkyboxPipeline() {
    /* -- Descriptor Layout -- */
    this->_singleCubemapLayout =
        vkutils::DescriptorSetLayoutBuilder(this->logicalDevice)
            .add_binding(0, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,
                         VK_SHADER_STAGE_FRAGMENT_BIT)
            .add_binding(1, VK_DESCRIPTOR_TYPE_SAMPLER,
                         VK_SHADER_STAGE_FRAGMENT_BIT)
            .managed_by(this->_globalObjects)
            .build();

    /* -- Pipeline Layout -- */
    this->_skyboxPipeline.layout =
        vkutils::PipelineLayoutBuilder(this->logicalDevice)
            .descriptor_set_layout(this->_gpuSceneDataDescriptorLayout)
            .descriptor_set_layout(this->_singleCubemapLayout)
            .push_constant(VK_SHADER_STAGE_VERTEX_BIT, sizeof(VkDeviceAddress))
            .managed_by(this->_globalObjects)
            .build();

    /* -- Shader Modules -- */
    const auto vertShader = vkutils::ShaderModuleBuilder(this->logicalDevice)
                                .spirvLoc("assets/shaders/skybox.vert.spv")
                                .build();
    const auto fragShader = vkutils::ShaderModuleBuilder(this->logicalDevice)
                                .spirvLoc("assets/shaders/skybox.frag.spv")
                                .build();

    /* -- Pipeline -- */
    this->_skyboxPipeline.pipeline =
        vkutils::GraphicsPipelineBuilder(this->logicalDevice)
            .layout(this->_skyboxPipeline.layout)
            .shader_stage(VK_SHADER_STAGE_VERTEX_BIT, vertShader)
            .shader_stage(VK_SHADER_STAGE_FRAGMENT_BIT, fragShader)
            .color_format(this->getColorAttachment().format)
            .depth_format(this->getDepthAttachment().format)
            .dynamic_state(VK_DYNAMIC_STATE_SCISSOR)
            .dynamic_state(VK_DYNAMIC_STATE_VIEWPORT)
            .dynamic_state(VK_DYNAMIC_STATE_RASTERIZATION_SAMPLES_EXT)
            .enable_alpha_blending()
            .enable_depth_test(VK_TRUE, VK_COMPARE_OP_GREATER_OR_EQUAL)
            .culling(VK_CULL_MODE_BACK_BIT, VK_FRONT_FACE_CLOCKWISE)
            .managed_by(this->_globalObjects)
            .build();

    vkDestroyShaderModule(this->logicalDevice, vertShader, nullptr);
    vkDestroyShaderModule(this->logicalDevice, fragShader, nullptr);
} // VulkanEngine::_initSkyboxPipeline

void VulkanEngine::_init_imgui() {
    assert(this->logicalDevice);

    /* -- Create ridiculous overkill descriptor pool for ImGui to use -- */

    const VkDescriptorPoolSize poolSizes[] = {
        {VK_DESCRIPTOR_TYPE_SAMPLER, 1'000},
        {VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1'000},
        {VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 1'000},
        {VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 1'000},
        {VK_DESCRIPTOR_TYPE_UNIFORM_TEXEL_BUFFER, 1'000},
        {VK_DESCRIPTOR_TYPE_STORAGE_TEXEL_BUFFER, 1'000},
        {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1'000},
        {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1'000},
        {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, 1'000},
        {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER_DYNAMIC, 1'000},
        {VK_DESCRIPTOR_TYPE_INPUT_ATTACHMENT, 1'000},
    };

    VkDescriptorPoolCreateInfo poolInfo{};
    poolInfo = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
        .flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT,

        .maxSets = 1'000,
        .poolSizeCount = static_cast<uint32_t>(std::size(poolSizes)),
        .pPoolSizes = poolSizes,
    };

    VkDescriptorPool imguiPool = VK_NULL_HANDLE;
    if (vkCreateDescriptorPool(this->logicalDevice, &poolInfo, nullptr,
                               &imguiPool) != VK_SUCCESS) {
        throw std::runtime_error("failed to create ImGui descriptor pool!");
    }

    /* -- Initialize Dear Imgui -- */

    // init core structures
    ImGui::CreateContext();

    // installs GLFW callbacks for us (will chain onto
    // application-installed callbacks)
    ImGui_ImplGlfw_InitForVulkan(this->window, true);

    // dynamic rendering attachment info
    VkPipelineRenderingCreateInfo pipelineInfo{};
    pipelineInfo = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO,

        .colorAttachmentCount = 1,
        .pColorAttachmentFormats = &this->swapChainImageFormat,
    };

    ImGui_ImplVulkan_InitInfo initInfo{};
    initInfo = {
        .Instance = this->instance,
        .PhysicalDevice = this->physicalDevice,
        .Device = this->logicalDevice,
        .QueueFamily = this->queueFamilies.graphicsFamily.value(),
        .Queue = this->graphicsQueue,
        .DescriptorPool = imguiPool,
        .MinImageCount = 3,
        .ImageCount = 3,

        .UseDynamicRendering = true,
        .PipelineRenderingCreateInfo = pipelineInfo,
    };

    ImGui_ImplVulkan_Init(&initInfo);
    ImGui_ImplVulkan_CreateFontsTexture(); // upload font texture

    // configure IO
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    // io.ConfigFlags |= ImGuiConfigFlags_ViewportsEnable;

    ImGui::StyleColorsDark();

    /* -- Register for deletion -- */

    this->_globalObjects.register_deletor(std::bind(
        vkDestroyDescriptorPool, this->logicalDevice, imguiPool, nullptr));
    this->_globalObjects.register_deletor(ImGui_ImplVulkan_Shutdown);

    /* -- Descriptor set for ImGui image display -- */

    this->_editorViewportDS = ImGui_ImplVulkan_AddTexture(
        this->_defaultSamplerLinear, this->stagingImageNoAlphaView,
        VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
} // VulkanEngine::_init_imgui()

void VulkanEngine::initCamera() {
    this->_camera = new FreeflyCamera();
    this->_camera->initOrientation({0.f, 0.1f, 5.f}, glm::vec3(0.f),
                                   {0.f, 1.f, 0.f});
    this->_camera->initFrustum(Camera::ProjectionType::PERSPECTIVE,
                               glm::half_pi<float>(), 1E4f, 1E-2f);

    // this->camera =
    //     vxn::ArcballCam({35.f, 20.f, -35.f}, {0.f, 1.f, 0.f}, {0.f, 1.f,
    //     0.f});
    // this->camera = ArcballCam(0.f, 3.f * glm::pi<float>() / 4.f, 90.f);
}

void VulkanEngine::mainLoop(void) {
    // keep the window open, until it shouldn't be
    while (!glfwWindowShouldClose(this->window)) {
        // start the clock!
        const auto startTime = std::chrono::system_clock::now();

        glfwPollEvents();

        // imgui new frame
        ImGui_ImplVulkan_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        ImGui::DockSpaceOverViewport(0, ImGui::GetMainViewport());

        if (ImGui::Begin("Stats")) {
            ImGui::Text("Frametime %f ms", this->_engineStats.frameTime);
            ImGui::Text("Draw time %f ms", this->_engineStats.meshDrawTime);
            ImGui::Text("Update time %f ms",
                        this->_engineStats.sceneUpdateTime);
            ImGui::Text("Triangles %i", this->_engineStats.triangleCount);
            ImGui::Text("Draw calls %i", this->_engineStats.drawcallCount);
            ImGui::Text("Camera world-space position (%.3f, %.3f, %.3f)",
                        this->_camera->getPosition().x,
                        this->_camera->getPosition().y,
                        this->_camera->getPosition().z);
        }
        ImGui::End();

        // ImGui window to control push constants
        if (ImGui::Begin("Controls")) {
            ImGui::SliderFloat("Render Scale", &this->_renderScale, 0.3f, 1.f);
            ImGui::SliderFloat("Model Scale", &this->_modelScale, 0.1f, 100.f);
            ImGui::SameLine();
            if (ImGui::Button("Reset")) {
                this->_modelScale = 1.f;
            }
            if (ImGui::BeginCombo(
                    "MSAA", vkutils::sampleCountStr(this->msaaSamples).c_str(),
                    0)) {
                for (const auto& count : this->_renderAvailSampleCounts) {
                    const bool isSelected = (count == this->msaaSamples);

                    if (ImGui::Selectable(
                            vkutils::sampleCountStr(count).c_str(),
                            isSelected)) {
                        this->msaaSamples = count;
                    }

                    if (isSelected) {
                        ImGui::SetItemDefaultFocus();
                    }
                }
                ImGui::EndCombo();
            }
            ImGui::Checkbox(std::format("Sample-rate shading (minimum {:.2f})",
                                        this->getSampleShadingMinFrac())
                                .c_str(),
                            &this->sampleShadingEnabled);

            ImGui::Spacing();
            ImGui::Checkbox("Albedo map",
                            reinterpret_cast<bool*>(&this->_materialAlbedo));
            ImGui::Checkbox("Roughness map",
                            reinterpret_cast<bool*>(&this->_materialRoughness));
            ImGui::Checkbox("Metallic map",
                            reinterpret_cast<bool*>(&this->_materialMetallic));
            ImGui::Checkbox("Occlusion map",
                            reinterpret_cast<bool*>(&this->_materialOcclusion));
            ImGui::Checkbox("Emissive map",
                            reinterpret_cast<bool*>(&this->_materialEmissive));
            ImGui::Checkbox("Normal map",
                            reinterpret_cast<bool*>(&this->_materialNormal));
            ImGui::Checkbox("Light attenuation (inverse-square law)",
                            reinterpret_cast<bool*>(&this->_lightAttenuation));
            ImGui::Spacing();

            ImGui::Checkbox("Infinite grid", &this->_drawGrid);

            ImGui::Spacing();
            ImGui::Text("Camera projection technique:");
            ImGui::RadioButton(
                "Perspective", reinterpret_cast<int*>(&this->_cameraProjection),
                static_cast<int>(Camera::ProjectionType::PERSPECTIVE));
            ImGui::SameLine();
            ImGui::RadioButton(
                "Orthographic",
                reinterpret_cast<int*>(&this->_cameraProjection),
                static_cast<int>(Camera::ProjectionType::ORTHOGRAPHIC));
            ImGui::Spacing();

            // enumerate model files
            for (const auto& entry :
                 std::filesystem::directory_iterator("assets/models/")) {
                if (entry.path().extension() == ".glb" ||
                    entry.path().extension() == ".gltf") {
                    this->_glbFiles.insert(entry.path());
                }
            }

            // need something to default to
            if (this->_selectedGlb.empty() && !this->_glbFiles.empty()) {
                this->_selectedGlb = *this->_glbFiles.begin();
            }

            // ImGui::Combo(
            //     "glTF Scene File", &selectedIdx,
            //     [](void* data, const int n) {
            //         return static_cast<const char**>(data)[n];
            //     },
            //     filespan.data(), static_cast<int>(filespan.size()));

            if (ImGui::BeginCombo("glTF Scene File", this->_selectedGlb.c_str(),
                                  0)) {
                for (const auto& file : this->_glbFiles) {
                    const bool isSelected = (file == this->_selectedGlb);

                    if (ImGui::Selectable(file.c_str(), isSelected)) {
                        this->_selectedGlb = file;
                        this->_meshLoaded = false;
                    }

                    if (isSelected) {
                        ImGui::SetItemDefaultFocus();
                    }
                }

                ImGui::EndCombo();
            }

            // enumerate hdri files
            for (const auto& entry :
                 std::filesystem::directory_iterator("assets/textures/")) {
                if (entry.path().extension() == ".hdr") {
                    this->_hdriFiles.insert(entry.path());
                }
            }

            // need something to default to
            if (this->_selectedHDRi.empty() && !this->_hdriFiles.empty()) {
                this->_selectedHDRi = *this->_hdriFiles.begin();
            }

            if (ImGui::BeginCombo("HDRi Environment Map",
                                  this->_selectedHDRi.c_str(), 0)) {
                for (const auto& file : this->_hdriFiles) {
                    const bool isSelected = (file == this->_selectedHDRi);

                    if (ImGui::Selectable(file.c_str(), isSelected)) {
                        this->_selectedHDRi = file;
                        // this->_meshLoaded = false;
                    }

                    if (isSelected) {
                        ImGui::SetItemDefaultFocus();
                    }
                }

                ImGui::EndCombo();
            }

            // auto& selected =
            //     this->_backgroundEffects.at(this->_currentBackgroundEffect);
            //
            // ImGui::Text("Selected effect:", selected.name);
            //
            // ImGui::SliderInt("Effect Index", &this->_currentBackgroundEffect,
            // 0,
            //                  this->_backgroundEffects.size() - 1);
            //
            // ImGui::InputFloat4("data1", (float*)&selected.data.data1);
            // ImGui::InputFloat4("data2", (float*)&selected.data.data2);
            // ImGui::InputFloat4("data3", (float*)&selected.data.data3);
            // ImGui::InputFloat4("data4", (float*)&selected.data.data4);
        }
        ImGui::End();

        // render the viewport last so that controls can affect rendering in
        // real-time
        if (ImGui::Begin("Viewport")) {
            { // update viewport size
                const ImVec2 view = ImGui::GetContentRegionAvail();
                this->_viewportExt.width = view.x;
                this->_viewportExt.height = view.y;
            }

            // calculate what percent of the framebuffer is covered by render
            const f32 pct_u = this->_renderScale *
                              static_cast<f32>(this->_viewportExt.width) /
                              static_cast<f32>(this->stagingImage.extent.width);
            const f32 pct_v =
                this->_renderScale *
                static_cast<f32>(this->_viewportExt.height) /
                static_cast<f32>(this->stagingImage.extent.height);

            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0.f, 0.f));
            ImGui::ImageButton(
                "ViewportBtn",
                reinterpret_cast<ImTextureID>(this->_editorViewportDS),
                ImVec2(this->_viewportExt.width, this->_viewportExt.height),
                ImVec2(0.f, 0.f), ImVec2(pct_u, pct_v));
            ImGui::PopStyleVar();

            if (ImGui::IsItemHovered()) {
                // calculate relative cursor position
                const ImVec2 cursorPosAbs = ImGui::GetMousePos();
                const ImVec2 windowPosAbs = ImGui::GetItemRectMax();
                const ImVec2 cursorPosRel =
                    ImVec2(cursorPosAbs.x - windowPosAbs.x,
                           cursorPosAbs.y - windowPosAbs.y);

                dynamic_cast<FreeflyCamera*>(this->_camera)
                    ->cursorMove(cursorPosAbs.x, cursorPosAbs.y,
                                 this->_viewportExt.width,
                                 this->_viewportExt.height,
                                 ImGui::IsItemActive());
            }
        }
        ImGui::End();

        // calculate internal draw structures
        ImGui::Render();

        if (!this->_meshLoaded && !this->_selectedGlb.empty()) {
            this->loadModel(this->_selectedGlb);
        }
        if (!this->_selectedHDRi.empty()) {
            this->_loadEnvironmentMap(this->_selectedHDRi);
        }

        // choose new internal render resolution
        this->_calculateInternalResolution();

        this->_update_scene();
        this->drawFrame();

        // resize the swap chain if it's become invalid
        if (this->framebufferResized) {
            this->framebufferResized = false;
            this->recreateSwapChain();
        }

        // stop the clock!
        const auto endTime = std::chrono::system_clock::now();

        // measure as us, multiply to ms (gives us 3 decimal places)
        const auto elapsedMicroS =
            std::chrono::duration_cast<std::chrono::microseconds>(endTime -
                                                                  startTime);
        this->_engineStats.frameTime = elapsedMicroS.count() / 1'000.0;
    }
}

void VulkanEngine::cleanup(void) {
    // wait for all operations to finish before shutting down
    vkDeviceWaitIdle(this->logicalDevice);

    this->_sceneLoader.cleanup(); // destroy cached scene data

    // free framebuffers, image views, depth buffer, and swap chain
    this->cleanupSwapChain();

    // flush per-frame objects
    for (auto& manager : this->perFrameObjects) {
        manager.flush();
    }

    // flush global objects
    this->_globalObjects.flush();

    // vkDestroyPipeline(this->logicalDevice, this->graphicsPipeline,
    // nullptr);
    //// created during graphics pipeline creation
    // vkDestroyPipelineLayout(this->logicalDevice, this->pipelineLayout,
    // nullptr);

    //// sets allocated from pool freed automatically w/ pool
    // vkDestroyDescriptorPool(this->logicalDevice, this->descriptorPool,
    // nullptr);
    //// keep descriptor set layout around until program end, in case we
    /// want to / create new graphics pipelines
    // vkDestroyDescriptorSetLayout(this->logicalDevice,
    // this->descriptorSetLayout,
    //                              nullptr);

    // vkDestroyRenderPass(this->logicalDevice, this->renderPass, nullptr);

    vkDestroyFence(this->logicalDevice, this->_immFence, nullptr);

    for (std::size_t i = 0; i < MAX_FRAMES_IN_FLIGHT; ++i) {
        vkDestroyFence(this->logicalDevice, this->inFlightFences.at(i),
                       nullptr);
        vkDestroySemaphore(this->logicalDevice,
                           this->renderFinishedSemaphores.at(i), nullptr);
        vkDestroySemaphore(this->logicalDevice,
                           this->imageAvailableSemaphores.at(i), nullptr);
    }

    // texture resources
    vkDestroySampler(this->logicalDevice, this->textureSampler, nullptr);
    // vkDestroyImageView(this->logicalDevice,
    //  this->textureImageView, nullptr);
    //  vkDestroyImage(this->logicalDevice, this->textureImage, nullptr);
    //  vkFreeMemory(this->logicalDevice, this->textureImageMemory,
    //  nullptr);

    // all command buffers allocated from a pool are freed when the pool is
    // destroyed
    vkDestroyCommandPool(this->logicalDevice, this->_immTransferCommandPool,
                         nullptr);
    for (const auto pool : this->frameCommandPools) {
        vkDestroyCommandPool(this->logicalDevice, pool, nullptr);
    }
    vkDestroyCommandPool(this->logicalDevice, this->_immGraphicsCommandPool,
                         nullptr);

    // for (std::size_t i = 0; i < MAX_FRAMES_IN_FLIGHT; ++i) {
    //     vkDestroyBuffer(this->logicalDevice, this->uniformBuffers.at(i),
    //                     nullptr);
    //     vkFreeMemory(this->logicalDevice,
    //     this->uniformBuffersMemory.at(i),
    //                  nullptr);
    // }

    // vkDestroyBuffer(this->logicalDevice, this->indexBuffer, nullptr);
    // vkFreeMemory(this->logicalDevice, this->indexBufferMemory, nullptr);

    // vkDestroyBuffer(this->logicalDevice, this->vertexBuffer, nullptr);
    // vkFreeMemory(this->logicalDevice, this->vertexBufferMemory,
    // nullptr);

    vmaDestroyAllocator(this->allocator);

    // logical device doesn't interact directly with instance; need to
    // destroy it separately note: queues are implicitly destroyed with
    // device
    vkDestroyDevice(this->logicalDevice, nullptr);

    // doesn't matter which platform, all use the same surface destroy
    vkDestroySurfaceKHR(this->instance, this->surface, nullptr);

#if ENABLE_VALIDATION_LAYERS
    this->DestroyDebugUtilsMessengerEXT(this->instance, this->debugMessenger,
                                        nullptr);
#endif

    // instance only gets destroyed right before exit
    // note: physicalDevice implicitly destroyed with instance
    // note: instance-specific debug messenger destroyed with instance
    vkDestroyInstance(this->instance, nullptr);

    // glfwDestroyWindow(this->window);
    glfwTerminate();
}

VkResult VulkanEngine::CreateDebugUtilsMessengerEXT(
    const VkInstance instance,
    const VkDebugUtilsMessengerCreateInfoEXT* pCreateInfo,
    const VkAllocationCallbacks* pAllocator,
    VkDebugUtilsMessengerEXT* pDebugMessenger) {
    // look up function address
    auto func = (PFN_vkCreateDebugUtilsMessengerEXT)vkGetInstanceProcAddr(
        instance, "vkCreateDebugUtilsMessengerEXT");

    if (func != nullptr) {
        // call the function if it exists
        return func(instance, pCreateInfo, pAllocator, pDebugMessenger);
    } else {
        return VK_ERROR_EXTENSION_NOT_PRESENT;
    }
}

void VulkanEngine::framebufferResizeCallback(GLFWwindow* window, int width,
                                             int height) {
    auto app = static_cast<VulkanEngine*>(glfwGetWindowUserPointer(window));
    app->framebufferResized = true;

    // pass through correct dimensions, not what's reported by GLFW
    // dynamic_cast<FreeflyCamera*>(app->_camera)
    //     ->handleFramebufferResizeEvent(window, app->swapChainExtent.width,
    //                                    app->swapChainExtent.height);
}

void VulkanEngine::mouseScrollCallback(GLFWwindow* window, double xoffset,
                                       double yoffset) {
    auto app = static_cast<VulkanEngine*>(glfwGetWindowUserPointer(window));
    // app->_camera->zoom(yoffset * 0.2f);
}

void VulkanEngine::mouseButtonCallback(GLFWwindow* window, int button,
                                       int action, int mods) {
    auto app = static_cast<VulkanEngine*>(glfwGetWindowUserPointer(window));

    dynamic_cast<FreeflyCamera*>(app->_camera)
        ->handleMouseButtonEvent(window, button, action, mods);

    // if (button == GLFW_MOUSE_BUTTON_LEFT) {
    //     app->mouseLeftButtonState = action;
    // }
}

void VulkanEngine::mouseMoveCallback(GLFWwindow* window, double xpos,
                                     double ypos) {
    const auto app =
        static_cast<VulkanEngine*>(glfwGetWindowUserPointer(window));

    // let ImGui capture the mouse when user is dragging windows around
    // if (!ImGui::GetIO().WantCaptureMouse) {
    //     dynamic_cast<FreeflyCamera*>(app->_camera)
    //         ->handleMouseMoveEvent(window, xpos, ypos);
    // }

    // if (app->mouseLeftButtonState == GLFW_PRESS) {
    //     int viewPortWidth = 0, viewPortHeight = 0;
    //     glfwGetFramebufferSize(window, &viewPortWidth, &viewPortHeight);
    //
    //     // theta can do full rotation, phi can do half
    //     const float thetaStep =
    //         (glm::tau<float>() / static_cast<float>(viewPortWidth));
    //     const float phiStep =
    //         (glm::pi<float>() / static_cast<float>(viewPortHeight));
    //
    //     // how much did the user move the mouse?
    //     const float dTheta =
    //         static_cast<float>(xpos - app->cursorX) * thetaStep;
    //     const float dPhi = static_cast<float>(ypos - app->cursorY) * phiStep;
    //
    //     static_cast<FreeflyCamera*>(app->_camera)->rotate(dTheta, dPhi);
    //
    //     // app->camera.rotate((xpos - app->cursorX) * 5e-3f,
    //     //                    (ypos - app->cursorY) * 5e-3f);
    // }

    // app->cursorX = xpos;
    // app->cursorY = ypos;
}

void VulkanEngine::keyCallback(GLFWwindow* window, int key, int scancode,
                               int action, int mods) {
    const auto app =
        static_cast<VulkanEngine*>(glfwGetWindowUserPointer(window));

    dynamic_cast<FreeflyCamera*>(app->_camera)
        ->handleKeyEvent(window, key, scancode, action, mods);
}

void VulkanEngine::DestroyDebugUtilsMessengerEXT(
    const VkInstance instance, const VkDebugUtilsMessengerEXT& debugMessenger,
    const VkAllocationCallbacks* pAllocator) {
    auto func = (PFN_vkDestroyDebugUtilsMessengerEXT)vkGetInstanceProcAddr(
        instance, "vkDestroyDebugUtilsMessengerEXT");

    if (func != nullptr) {
        func(instance, debugMessenger, pAllocator);
    }
}

void VulkanEngine::populateDebugMessengerCreateInfo(
    VkDebugUtilsMessengerCreateInfoEXT& createInfo) {
    createInfo = {
        .sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT,

        // which severities/types of messages should trigger the callback
        // note: below is all possible values
        .messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_VERBOSE_BIT_EXT |
                           VK_DEBUG_UTILS_MESSAGE_SEVERITY_INFO_BIT_EXT |
                           VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT |
                           VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT,
        .messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT |
                       VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT |
                       VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT,

        .pfnUserCallback = this->debugCallback,
        .pUserData = nullptr, // optional
    };
}

void VulkanEngine::setupDebugMessenger(void) {
#if !ENABLE_VALIDATION_LAYERS
    return;
#endif

    VkDebugUtilsMessengerCreateInfoEXT createInfo;
    this->populateDebugMessengerCreateInfo(createInfo);

    if (this->CreateDebugUtilsMessengerEXT(this->instance, &createInfo, nullptr,
                                           &this->debugMessenger) !=
        VK_SUCCESS) {
        throw std::runtime_error("failed to set up debug messenger!");
    }

    // this->register_deletor(std::bind(this->DestroyDebugUtilsMessengerEXT,
    //                                  this->instance,
    //                                  this->debugMessenger,
    //                                  VK_NULL_HANDLE),
    //                        this->deletors);
}

void VulkanEngine::createInstance(void) {
#if ENABLE_VALIDATION_LAYERS
    if (!this->checkValidationLayerSupport()) {
        throw std::runtime_error(
            "validation layers required, but not available!");
    }
#endif

    /* this is all technically optional, but providing this info could
     * allow the driver to do some optimizations (in the case of a
     * well-known application/engine) */
    VkApplicationInfo appInfo{
        .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
        .pApplicationName = "Hello Triangle",
        .applicationVersion = VK_MAKE_VERSION(1, 0, 0),
        .pEngineName = "VixEn",
        .engineVersion = VK_MAKE_VERSION(1, 0, 0),
        .apiVersion = VK_API_VERSION_1_3,
    };

    // need to ask GLFW which extensions it wants
    const auto extensions = this->getRequiredExtensions();

    // check if the driver can support the extensions GLFW wants
    if (!this->checkExtensionSupport(extensions)) {
        throw std::runtime_error("GLFW extension requirements not met!");
    }

#if ENABLE_VALIDATION_LAYERS
    VkDebugUtilsMessengerCreateInfoEXT debugCreateInfo;
    this->populateDebugMessengerCreateInfo(debugCreateInfo);
#endif

    /* this one is ~not~ optional
     * choose global extensions and validation layers */
    VkInstanceCreateInfo createInfo{
        .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,

    // creates separate debug messenger just for instance
    // creation/destruction
#if ENABLE_VALIDATION_LAYERS
        .pNext = (VkDebugUtilsMessengerCreateInfoEXT*)&debugCreateInfo,
#endif

        .pApplicationInfo = &appInfo,

    // global validation layers to enable
#if ENABLE_VALIDATION_LAYERS
        .enabledLayerCount = static_cast<uint32_t>(validationLayers.size()),
        .ppEnabledLayerNames = validationLayers.data(),
#else
        .enabledLayerCount = 0,
#endif

        // global extensions to enable
        .enabledExtensionCount = static_cast<uint32_t>(extensions.size()),
        .ppEnabledExtensionNames = extensions.data(),
    };

    // finally, create the instance
    VK_CHECK(vkCreateInstance(&createInfo, nullptr, &this->instance));

    // vxn::vkutils::create_object<VkInstance>(&createInfo, VK_NULL_HANDLE,
    // &this->instance);

    // this->register_deletor(
    //     std::bind(vkDestroyInstance, this->instance, nullptr),
    //     this->deletors);
}

std::vector<const char*> VulkanEngine::getRequiredExtensions(void) {
    uint32_t glfwExtensionCount = 0;
    const char** glfwExtensions =
        glfwGetRequiredInstanceExtensions(&glfwExtensionCount);

    // range constructor
    std::vector<const char*> extensions(glfwExtensions,
                                        glfwExtensions + glfwExtensionCount);

#if ENABLE_VALIDATION_LAYERS
    // for debug message callbacks
    extensions.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
#endif

    return extensions;
}

bool VulkanEngine::checkExtensionSupport(
    const std::vector<const char*>& requested) {
    uint32_t availableExtensionCnt = 0;
    /* leave last parameter empty to get just the count so we can allocate
     * a buffer */
    vkEnumerateInstanceExtensionProperties(nullptr, &availableExtensionCnt,
                                           nullptr);

    // determine which extensions are available
    std::vector<VkExtensionProperties> availableExtensions(
        availableExtensionCnt);
    vkEnumerateInstanceExtensionProperties(nullptr, &availableExtensionCnt,
                                           availableExtensions.data());

    std::cout << "\nAvailable global extensions:\n";
    for (const auto& ext : availableExtensions) {
        std::cout << '\t' << ext.extensionName << '\n';
    }

    std::cout << "\nGlobal extensions required by the application:\n";
    for (std::size_t i = 0; i < requested.size(); ++i) {
        std::cout << '\t' << requested[i];

        bool found = false;
        for (const auto& ext : availableExtensions) {
            if (std::string(ext.extensionName) == std::string(requested[i])) {
                std::cout << "\t(found)\n";
                found = true;
                break;
            }
        }

        if (!found) {
            std::cout << "\t(not found)\n";
            return false;
        }
    }

    return true;
}

bool VulkanEngine::checkValidationLayerSupport(void) {
    // determine which layers are available
    uint32_t layerCnt = 0;
    vkEnumerateInstanceLayerProperties(&layerCnt, nullptr);

    std::vector<VkLayerProperties> availableLayers(layerCnt);
    vkEnumerateInstanceLayerProperties(&layerCnt, availableLayers.data());

    std::cout << "\nAvailable validation layers:\n";
    for (const auto& layer : availableLayers) {
        std::cout << '\t' << layer.layerName << '\n';
    }

    // verify that each required layer is available
    std::cout << "\nValidation layers requested:\n";
    for (const auto& layer : validationLayers) {
        std::cout << '\t' << layer;

        bool found = false;
        for (const auto& avail : availableLayers) {
            if (std::string(avail.layerName) == std::string(layer)) {
                std::cout << "\t(found)\n";
                found = true;
                break;
            }
        }

        if (!found) {
            std::cout << "\t(not found)\n";
            return false;
        }
    }

    return true;
}

VKAPI_ATTR VkBool32 VKAPI_CALL VulkanEngine::debugCallback(
    VkDebugUtilsMessageSeverityFlagBitsEXT messageSeverity,
    VkDebugUtilsMessageTypeFlagsEXT messageType,
    const VkDebugUtilsMessengerCallbackDataEXT* pCallbackData,
    void* pUserData) {
    std::cerr << "validation layer: " << pCallbackData->pMessage << std::endl;

    // indicates if the call that triggered this callback should be aborted
    // basically only used to test the validation layers themselves
    return VK_FALSE;
}

void VulkanEngine::createSurface(void) {
    // Wayland-specific code!
    // VkWaylandSurfaceCreateInfoKHR createInfo{};
    // createInfo = {
    //    .sType = VK_STRUCTURE_TYPE_WAYLAND_SURFACE_CREATE_INFO_KHR,
    //    .display = glfwGetWaylandDisplay(),
    //    .surface = glfwGetWaylandWindow(this->window),
    //};

    // create the actual surface object
    // note: technically this is a WSI extension function, but the standard
    // loader includes it so we don't have to explicitly load it
    // if (vkCreateWaylandSurfaceKHR(this->instance, &createInfo, nullptr,
    //                              &this->surface) != VK_SUCCESS) {
    //    throw std::runtime_error("failed to create window surface!");
    //}

    // Platform-agnostic code! (GLFW will do the above, but with the subtle
    // differences for the current platform)
    if (glfwCreateWindowSurface(this->instance, this->window, nullptr,
                                &this->surface) != VK_SUCCESS) {
        throw std::runtime_error("failed to create window surface!");
    }

    // this->register_deletor(std::bind(vkDestroySurfaceKHR,
    // this->instance,
    //                                  this->surface, VK_NULL_HANDLE),
    //                        this->deletors);
}

void VulkanEngine::pickPhysicalDevice(void) {
    // determine if there are any devices with Vulkan support
    uint32_t deviceCnt = 0;
    vkEnumeratePhysicalDevices(this->instance, &deviceCnt, nullptr);

    if (deviceCnt == 0) {
        throw std::runtime_error("failed to find GPUs with Vulkan support!");
    }

    // allocate buffer and retrieve devices
    std::vector<VkPhysicalDevice> devices(deviceCnt);
    vkEnumeratePhysicalDevices(this->instance, &deviceCnt, devices.data());

    // check if any of the devices meet the requirements we need
    std::cout << "\nAvailable physical devices:\n";
    for (const auto& device : devices) {
        VkPhysicalDeviceProperties deviceProperties;
        vkGetPhysicalDeviceProperties(device, &deviceProperties);

        std::cout << '\t' << deviceProperties.deviceName << '\n';

        // just choose the first one we can use
        if (this->physicalDevice == VK_NULL_HANDLE &&
            this->isDeviceSuitable(device)) {
            this->physicalDevice = device;
            this->_renderAvailSampleCounts =
                vkutils::getRenderAvailSampleCounts(deviceProperties);
            assert(!this->_renderAvailSampleCounts.empty());
        }
    }

    // no devices we can use
    if (this->physicalDevice == VK_NULL_HANDLE) {
        throw std::runtime_error("failed to find a suitable GPU!");
    }

    // store queue family indices
    this->queueFamilies = this->findQueueFamilies(this->physicalDevice);

    VkPhysicalDeviceProperties devProps;
    vkGetPhysicalDeviceProperties(this->physicalDevice, &devProps);
    std::cout << "\nChose physical device " << std::quoted(devProps.deviceName)
              << '\n';
}

bool VulkanEngine::isDeviceSuitable(const VkPhysicalDevice& device) {
    // query for basic properties
    // (e.g., name, type, supported Vulkan version)
    /* VkPhysicalDeviceProperties deviceProperties;
     * vkGetPhysicalDeviceProperties(device, &deviceProperties); */

    // query for optional features
    // (e.g., texture compression, 64-bit floats, multi-viewport rendering)
    VkPhysicalDeviceFeatures deviceFeatures;
    vkGetPhysicalDeviceFeatures(device, &deviceFeatures);

    // TODO query for all requested features using
    // vkGetPhysicalDeviceFeatures2

    // there are other things we can query
    // (e.g., device memory, queue families)
    const auto indices = this->findQueueFamilies(device);

    bool extensionsSupported = checkDeviceExtensionSupport(device);

    // if we have swap chains, see if they're adequate
    bool swapChainAdequate = false;
    if (extensionsSupported) {
        auto swapChainSupport = this->querySwapChainSupport(device);
        // for now we just want one supported image format and one
        // supported presentation mode
        swapChainAdequate = !swapChainSupport.formats.empty() &&
                            !swapChainSupport.presentModes.empty();
    }

    return indices.isComplete() && extensionsSupported && swapChainAdequate &&
           deviceFeatures.samplerAnisotropy;
}

vxn::vkutils::QueueFamilyIndices
VulkanEngine::findQueueFamilies(VkPhysicalDevice device) {
    // assign index to queue familes that could be found
    vxn::vkutils::QueueFamilyIndices indices;

    // query for available queue families
    uint32_t queueFamilyCnt = 0;
    vkGetPhysicalDeviceQueueFamilyProperties(device, &queueFamilyCnt, nullptr);

    std::vector<VkQueueFamilyProperties> queueFamilies(queueFamilyCnt);
    vkGetPhysicalDeviceQueueFamilyProperties(device, &queueFamilyCnt,
                                             queueFamilies.data());

    for (uint32_t i = 0; i < queueFamilies.size(); ++i) {
        // check for drawing support
        if (queueFamilies.at(i).queueFlags & VK_QUEUE_GRAPHICS_BIT) {
            indices.graphicsFamily = i;
        }

        // check for present support
        VkBool32 presentSupport = VK_FALSE;
        vkGetPhysicalDeviceSurfaceSupportKHR(device, i, this->surface,
                                             &presentSupport);
        if (presentSupport) {
            indices.presentFamily = i;
        }

        // check for transfer support
        if ((queueFamilies.at(i).queueFlags & VK_QUEUE_TRANSFER_BIT) &&
            !(queueFamilies.at(i).queueFlags & VK_QUEUE_GRAPHICS_BIT)) {
            indices.transferFamily = i;
        }

        // early exit if we've already found all the fams we need
        if (indices.isComplete()) {
            break;
        }
    }

    return indices;
}

bool VulkanEngine::checkDeviceExtensionSupport(VkPhysicalDevice device) {
    // query for available extensions
    uint32_t extensionCnt = 0;
    vkEnumerateDeviceExtensionProperties(device, nullptr, &extensionCnt,
                                         nullptr);

    std::vector<VkExtensionProperties> availableExtensions(extensionCnt);
    vkEnumerateDeviceExtensionProperties(device, nullptr, &extensionCnt,
                                         availableExtensions.data());

    /* std::unordered_set<std::string>
    * requiredExtensions(deviceExtensions.begin(), deviceExtensions.end());
    * for (const auto &extension : availableExtensions) {
    *   requiredExtensions.erase(extension.extensionName);
    * }

    * return requiredExtensions.empty(); */

    // check if requested extensions are among them
    std::cout << "\nAvailable device extensions:\n";
    for (const auto& extension : availableExtensions) {
        std::cout << '\t' << extension.extensionName << '\n';
    }

    std::cout << "\nDevice extensions required by the application:\n";
    for (const auto& extension : deviceExtensions) {
        std::cout << '\t' << extension;

        bool found = false;
        for (const auto& avail : availableExtensions) {
            if (std::string(avail.extensionName) == std::string(extension)) {
                std::cout << "\t(found)\n";
                found = true;
                break;
            }
        }

        if (!found) {
            std::cout << "\t(not found)\n";
            return false;
        }
    }

    return true;
}

void VulkanEngine::createLogicalDevice(void) {
    // only need to create one queue per unique family (they could be the
    // same)
    std::vector<VkDeviceQueueCreateInfo> queueCreateInfos;
    std::unordered_set<uint32_t> uniqueQueueFamilies = {
        this->queueFamilies.graphicsFamily.value(),
        this->queueFamilies.presentFamily.value(),
        this->queueFamilies.transferFamily.value(),
    };

    // queue priority required even if there's only one queue
    float queuePriority = 1.f;

    for (const auto queueFamily : uniqueQueueFamilies) {
        // create a single queue in each of the unique families
        queueCreateInfos.push_back(VkDeviceQueueCreateInfo{
            .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
            .queueFamilyIndex = queueFamily,
            .queueCount = 1,
            .pQueuePriorities = &queuePriority,
        });
    }

    VkPhysicalDeviceFeatures deviceFeatures{};
    deviceFeatures = {
        .imageCubeArray = VK_TRUE,
        .sampleRateShading = VK_TRUE, // enable sample-rate shading
        .fillModeNonSolid = VK_TRUE,
        .samplerAnisotropy = VK_TRUE, // enable anisotropic filtering
    };

    VkPhysicalDeviceExtendedDynamicState3FeaturesEXT
        extendedDynamicState3Features = {
            .sType =
                VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_EXTENDED_DYNAMIC_STATE_3_FEATURES_EXT,

            // dynamic state for MSAA samples (CANNOT toggle sample-rate
            // shading, that requires real pipeline permutations)
            .extendedDynamicState3RasterizationSamples = VK_TRUE,
        };

    VkPhysicalDeviceVulkan12Features version12Features{};
    version12Features = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES,
        .pNext = &extendedDynamicState3Features,

        // features for bindless textures and buffers
        .descriptorIndexing = VK_TRUE,
        .bufferDeviceAddress = VK_TRUE,
    };

    VkPhysicalDeviceVulkan13Features version13Features{};
    version13Features = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES,
        .pNext = &version12Features,

        .synchronization2 = VK_TRUE, // for better synchro
        .dynamicRendering = VK_TRUE, // get rid of render passes/framebuffers!
        .maintenance4 = VK_TRUE,     // for SPIR-V OpExecutionMode LocalSizeId
    };

    // VkPhysicalDeviceVulkan14Features version14Features{};
    // version14Features = {
    //     .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_4_FEATURES,
    //     .pNext = &version13Features,

    //    .maintenance5 = VK_TRUE, // to allow VK_REMAINING_ARRAY_LAYERS in
    //                             // VkImageSubresourceLayers
    //};

    VkPhysicalDeviceFeatures2 deviceFeatures2{};
    deviceFeatures2 = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2,
        .pNext = &version13Features,
        .features = deviceFeatures,
    };

    VkDeviceCreateInfo createInfo{};
    createInfo = {
        .sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
        .pNext = &deviceFeatures2,

        // queues
        .queueCreateInfoCount = static_cast<uint32_t>(queueCreateInfos.size()),
        .pQueueCreateInfos = queueCreateInfos.data(),

    // validation layers (deprecated, included for compatibility)
#if ENABLE_VALIDATION_LAYERS
        .enabledLayerCount = static_cast<uint32_t>(validationLayers.size()),
        .ppEnabledLayerNames = validationLayers.data(),
#else
        .enabledLayerCount = 0,
#endif

        // extensions (don't need any for now)
        .enabledExtensionCount = static_cast<uint32_t>(deviceExtensions.size()),
        .ppEnabledExtensionNames = deviceExtensions.data(),

        // features
        .pEnabledFeatures = nullptr,
    };

    // finally, ask the driver to create the logical device
    if (vkCreateDevice(this->physicalDevice, &createInfo, nullptr,
                       &this->logicalDevice) != VK_SUCCESS) {
        throw std::runtime_error("failed to create logical device!");
    }

    // this->register_deletor(
    //     std::bind(vkDestroyDevice, this->logicalDevice, VK_NULL_HANDLE),
    //     this->deletors);

    // get handles to the queues created with the device
    // note: we can just use index 0 since we only have one queue per family
    vkGetDeviceQueue(this->logicalDevice,
                     this->queueFamilies.graphicsFamily.value(), 0,
                     &this->graphicsQueue);
    vkGetDeviceQueue(this->logicalDevice,
                     this->queueFamilies.presentFamily.value(), 0,
                     &this->presentQueue);
    vkGetDeviceQueue(this->logicalDevice,
                     this->queueFamilies.transferFamily.value(), 0,
                     &this->transferQueue);
}

void VulkanEngine::createMemoryAllocator() {
    VmaAllocatorCreateInfo allocInfo{};
    allocInfo = {
        // we want to be able to use GPU pointers
        .flags = VMA_ALLOCATOR_CREATE_BUFFER_DEVICE_ADDRESS_BIT,
        .physicalDevice = this->physicalDevice,
        .device = this->logicalDevice,
        .instance = this->instance,
        .vulkanApiVersion = VK_API_VERSION_1_3,
    };

    vmaCreateAllocator(&allocInfo, &this->allocator);
}

vxn::vkutils::SwapChainSupportDetails
VulkanEngine::querySwapChainSupport(VkPhysicalDevice device) {
    vxn::vkutils::SwapChainSupportDetails details;

    // query surface capabilities
    vkGetPhysicalDeviceSurfaceCapabilitiesKHR(device, this->surface,
                                              &details.capabilities);

    // query supported surface formats
    uint32_t formatCnt = 0;
    vkGetPhysicalDeviceSurfaceFormatsKHR(device, this->surface, &formatCnt,
                                         nullptr);

    if (formatCnt != 0) {
        details.formats.resize(formatCnt);
        vkGetPhysicalDeviceSurfaceFormatsKHR(device, this->surface, &formatCnt,
                                             details.formats.data());
    }

    // query supported presentation modes
    uint32_t presentModeCnt = 0;
    vkGetPhysicalDeviceSurfacePresentModesKHR(device, this->surface,
                                              &presentModeCnt, nullptr);

    if (presentModeCnt != 0) {
        details.presentModes.resize(presentModeCnt);
        vkGetPhysicalDeviceSurfacePresentModesKHR(device, this->surface,
                                                  &presentModeCnt,
                                                  details.presentModes.data());
    }

    return details;
}

VkSurfaceFormatKHR VulkanEngine::chooseSwapSurfaceFormat(
    const std::vector<VkSurfaceFormatKHR>& availableFormats) {
    // format specifies color channels and types, colorSpace indicates
    // whether SRGB is supported or not
    for (const auto& availableFormat : availableFormats) {
        if (availableFormat.format == VK_FORMAT_B8G8R8A8_SRGB &&
            availableFormat.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) {
            return availableFormat;
        }
    }

    // failing our preference for the standard format + SRGB, just get the
    // first one :(
    return availableFormats.at(0);
}

VkPresentModeKHR VulkanEngine::chooseSwapPresentMode(
    const std::vector<VkPresentModeKHR>& availablePresentModes) {
    // check if mailbox mode (triple buffering) is available to improve
    // latency Note: Having the framerate unlocked like this seems to fuck
    // up my laptop. Double buffering is much smoother. for (const auto&
    // availablePresentMode : availablePresentModes) {
    //    if (availablePresentMode == VK_PRESENT_MODE_MAILBOX_KHR) {
    //        return availablePresentMode;
    //    }
    //}

    // the only present mode guaranteed to exist (vertical sync)
    return VK_PRESENT_MODE_FIFO_KHR;
}

VkExtent2D
VulkanEngine::chooseSwapExtent(const VkSurfaceCapabilitiesKHR& capabilities) {
    if (capabilities.currentExtent.width ==
            std::numeric_limits<uint32_t>::max() &&
        capabilities.currentExtent.height ==
            std::numeric_limits<uint32_t>::max()) {
        // width/height set to special max val, need to choose best pixel
        // resolution manually
        int width = 0, height = 0;
        glfwGetFramebufferSize(this->window, &width, &height);

        return {
            // clamp values w/in range supported by driver (GLFW window is
            // bigger
            // than supported swap image????)
            .width = std::clamp(static_cast<uint32_t>(width),
                                capabilities.minImageExtent.width,
                                capabilities.maxImageExtent.width),
            .height = std::clamp(static_cast<uint32_t>(height),
                                 capabilities.minImageExtent.height,
                                 capabilities.maxImageExtent.height),
        };
    }

    // width/height already set, just match the window resolution
    return capabilities.currentExtent;
}

void VulkanEngine::createSwapChain(void) {
    // query all the information we need to make decisions about
    // configuration
    const auto swapChainSupport = querySwapChainSupport(this->physicalDevice);

    const auto extent = this->chooseSwapExtent(swapChainSupport.capabilities);
    const auto surfaceFormat =
        this->chooseSwapSurfaceFormat(swapChainSupport.formats);
    const auto presentMode =
        this->chooseSwapPresentMode(swapChainSupport.presentModes);

    // request one more image than the minimum to reduce application waiting
    // time when requesting images from the swap chain
    uint32_t imageCnt = swapChainSupport.capabilities.minImageCount + 1;

    // clamp to max
    // note: 0 is a special value that means there is no max
    if (swapChainSupport.capabilities.maxImageCount &&
        imageCnt > swapChainSupport.capabilities.maxImageCount) {
        imageCnt = swapChainSupport.capabilities.maxImageCount;
    }

    VkSwapchainCreateInfoKHR createInfo{};
    createInfo = {
        .sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR,

        // which surface should images be rendered to?
        .surface = this->surface,

        // details of swap chain images
        .minImageCount = imageCnt,
        .imageFormat = surfaceFormat.format,
        .imageColorSpace = surfaceFormat.colorSpace,
        .imageExtent = extent,
        .imageArrayLayers = 1, // only relevant for stereoscopic 3D (lmao)
        .imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT |
                      VK_IMAGE_USAGE_TRANSFER_DST_BIT,

        // transforms (rotations, flips, etc.) can be applied to entire
        // image we'll just leave them alone, though
        .preTransform = swapChainSupport.capabilities.currentTransform,

        // should the alpha channel be used for blending w/ other windows in
        // the window system? we'll just ignore the alpha channel
        .compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR,

        // when should images be accepted from the application and presented
        // to the screen?
        .presentMode = presentMode,

        // clips triangles obscured by other windows
        .clipped = VK_TRUE,

        // for now we'll pretend we never need to recreate the swap chain
        .oldSwapchain = VK_NULL_HANDLE,

        // more details filled in below
    };

    // how to handle images used by multiple queues (graphics and
    // presentation)
    uint32_t queueFamilyIndices[] = {this->queueFamilies.graphicsFamily.value(),
                                     this->queueFamilies.presentFamily.value()};

    if (this->queueFamilies.graphicsFamily !=
        this->queueFamilies.presentFamily) {
        // queues are actually different, we'll settle for the performance
        // loss of using concurrent mode to share images
        createInfo.imageSharingMode = VK_SHARING_MODE_CONCURRENT;

        // must specify sharing details in advance
        createInfo.queueFamilyIndexCount = 2;
        createInfo.pQueueFamilyIndices = queueFamilyIndices;
    } else {
        // queues are the same (likely), must obviously use exclusive mode
        createInfo.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;

        createInfo.queueFamilyIndexCount = 0;     // optional
        createInfo.pQueueFamilyIndices = nullptr; // optional
    }

    // ~finally~ create the swapchain
    if (vkCreateSwapchainKHR(this->logicalDevice, &createInfo, nullptr,
                             &this->swapChain) != VK_SUCCESS) {
        throw std::runtime_error("failed to create swap chain!");
    }

    this->_swapchainObjects.register_deletor(std::bind(
        vkDestroySwapchainKHR, this->logicalDevice, this->swapChain, nullptr));

    // retrieve swap chain image handles created by the driver
    // note: we only specified min number of images, driver could make more
    vkGetSwapchainImagesKHR(this->logicalDevice, this->swapChain, &imageCnt,
                            nullptr);
    this->swapChainImages.resize(imageCnt);

    vkGetSwapchainImagesKHR(this->logicalDevice, this->swapChain, &imageCnt,
                            this->swapChainImages.data());

    // store the image format and extent for later
    this->swapChainImageFormat = surfaceFormat.format;
    this->swapChainExtent = extent;

    // create an images view for each retrieved image
    this->swapChainImageViews.resize(this->swapChainImages.size());

    auto builder = vkutils::ImageViewBuilder(this->logicalDevice)
                       .format(this->swapChainImageFormat)
                       .aspect_color()
                       .managed_by(this->_swapchainObjects);

    for (size_t i = 0; i < this->swapChainImages.size(); ++i) {
        builder.image(this->swapChainImages.at(i));
        this->swapChainImageViews.at(i) = builder.build();
    }
}

void VulkanEngine::cleanupSwapChain(void) {
    // flush swapchain resources
    // note: swap chain images implicitly destroyed with swap chain
    this->_swapchainObjects.flush();
}

void VulkanEngine::recreateSwapChain(void) {
    int width = 0, height = 0;
    glfwGetFramebufferSize(this->window, &width, &height);

    // if window is minimized, wait until it's back in the foreground
    // Note: Not relevant for Wayland/GNOME window manager.
    while (width == 0 || height == 0) {
        glfwWaitEvents();
        glfwGetFramebufferSize(this->window, &width, &height);
    }

    // resources could still be in use by device
    vkDeviceWaitIdle(this->logicalDevice);

    // free the objects before re-creating them
    this->cleanupSwapChain();

    this->createSwapChain(); // image view got recreated here
    // this->_configureDescriptors();
    // this->createImageViews();
    // this->createColorResources();
    // this->createDepthResources(); // depth buffer should match color
    // buffer res this->createFramebuffers();
}

void VulkanEngine::_buildMultisampledRenderBuffers(const VkExtent3D ext) {
    this->multisampledColorAttachments.clear();

    // build separate image per available sample count
    for (const VkSampleCountFlagBits sampleCount :
         this->_renderAvailSampleCounts) {

        /* -- Color attachments -- */

        vkutils::AllocatedImage colorImg =
            vkutils::ImageBuilder(this->allocator)
                .extent(ext)
                .format(VK_FORMAT_R16G16B16A16_SFLOAT)
                .samples(sampleCount)
                .usage(
                    // allows graphics pipeline to write into it
                    VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT)
                .memory_usage(VMA_MEMORY_USAGE_GPU_ONLY)
                .managed_by(this->_globalObjects)
                .build();

        colorImg.imageView = vkutils::ImageViewBuilder(this->logicalDevice)
                                 .allocatedImage(colorImg)
                                 .aspect_color()
                                 .managed_by(this->_globalObjects)
                                 .build();

        // multisampled img never needs to transition again (aww it's passing)
        this->immediate_submit(
            vkutils::CommandType::GRAPHICS_CMD,
            [colorImg](VkCommandBuffer const cmd) {
                vkutils::transition_image_layout(
                    cmd, colorImg.image, colorImg.format,
                    VK_IMAGE_LAYOUT_UNDEFINED,
                    VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
            });

        this->multisampledColorAttachments.insert({sampleCount, colorImg});

        /* -- Depth attachments -- */

        vkutils::AllocatedImage depthImg =
            vkutils::ImageBuilder(this->allocator)
                .extent(ext)
                .format(this->findDepthFormat())
                .samples(sampleCount)
                .usage(VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT)
                .memory_usage(VMA_MEMORY_USAGE_GPU_ONLY)
                .managed_by(this->_globalObjects)
                .build();

        depthImg.imageView = vkutils::ImageViewBuilder(this->logicalDevice)
                                 .allocatedImage(depthImg)
                                 .aspect_depth()
                                 .managed_by(this->_globalObjects)
                                 .build();

        this->immediate_submit(
            vkutils::CommandType::GRAPHICS_CMD,
            [depthImg](VkCommandBuffer const cmd) {
                vkutils::transition_image_layout(
                    cmd, depthImg.image, depthImg.format,
                    VK_IMAGE_LAYOUT_UNDEFINED,
                    VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL);
            });

        this->multisampledDepthAttachments.insert({sampleCount, depthImg});
    }
} // VulkanEngine::_buildMultisampledRenderBuffers

void VulkanEngine::_createRenderAttachments() {
    // find and use largest desktop resolution for internal canvas
    int count = 0;
    const auto monitors = glfwGetMonitors(&count);

    VkExtent3D renderExtent = {0U, 0U, 1U};
    for (std::size_t i = 0; i < static_cast<std::size_t>(count); ++i) {
        if (const auto mode = glfwGetVideoMode(monitors[i]);
            mode->width * mode->height >=
            renderExtent.width * renderExtent.height) {
            renderExtent.width = mode->width;
            renderExtent.height = mode->height;
        }
    }

    /* -- Staging Image for Transfer to Swapchain -- */

    this->_buildMultisampledRenderBuffers(renderExtent);

    // this staging image is used as the resolve attachment and as a texture
    this->stagingImage =
        vkutils::ImageBuilder(this->allocator)
            .extent(renderExtent)
            // TODO: don't assume this format is available
            // the point is to get higher color/depth precision than swap
            // format
            .format(VK_FORMAT_R16G16B16A16_SFLOAT)
            // used for transfer operations
            .usage(VK_IMAGE_USAGE_TRANSFER_SRC_BIT |
                   VK_IMAGE_USAGE_TRANSFER_DST_BIT |
                   // allows compute shader to write into it
                   // VK_IMAGE_USAGE_STORAGE_BIT |
                   // allows graphics pipeline to write into it
                   VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT |
                   // allows ImGui to use as texture
                   VK_IMAGE_USAGE_SAMPLED_BIT)
            .share_concurrent({this->queueFamilies.graphicsFamily.value(),
                               this->queueFamilies.transferFamily.value()})
            .memory_usage(VMA_MEMORY_USAGE_GPU_ONLY)
            .managed_by(this->_globalObjects)
            .build();

    // build an image view for the staging image to use for rendering
    this->stagingImage.imageView =
        vkutils::ImageViewBuilder(this->logicalDevice)
            .allocatedImage(this->stagingImage)
            .aspect_color()
            .managed_by(this->_globalObjects)
            .build();

    // additional view without alpha for render-to-texture usage
    this->stagingImageNoAlphaView =
        vkutils::ImageViewBuilder(this->logicalDevice)
            .allocatedImage(this->stagingImage)
            .aspect_color()
            .components({.r = VK_COMPONENT_SWIZZLE_IDENTITY,
                         .g = VK_COMPONENT_SWIZZLE_IDENTITY,
                         .b = VK_COMPONENT_SWIZZLE_IDENTITY,
                         // discard alpha values
                         .a = VK_COMPONENT_SWIZZLE_ONE})
            .managed_by(this->_globalObjects)
            .build();
}

// VkImageView VulkanEngine::createImageView(const VkImage image,
//                                           const VkFormat format,
//                                           const VkImageAspectFlags
//                                           aspectFlags, const uint32_t
//                                           mipLevels) {
//     VkImageViewCreateInfo createInfo{};
//     createInfo = {
//         .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
//         .image = image,
//
//         // specify how the image should be interpreted
//         .viewType = VK_IMAGE_VIEW_TYPE_2D,
//         .format = format,
//
//         // allows you to swizzle the color channels around, or map them
//         to
//         // constants
//         .components =
//             {
//                 .r = VK_COMPONENT_SWIZZLE_IDENTITY,
//                 .g = VK_COMPONENT_SWIZZLE_IDENTITY,
//                 .b = VK_COMPONENT_SWIZZLE_IDENTITY,
//                 .a = VK_COMPONENT_SWIZZLE_IDENTITY,
//             },
//
//         // describes the image's purpose and which part to access
//         // we'll use them as color targets w/o multiple layers
//         .subresourceRange =
//             {
//                 .aspectMask = aspectFlags,
//                 .baseMipLevel = 0,
//                 .levelCount = mipLevels,
//                 .baseArrayLayer = 0,
//                 .layerCount = VK_REMAINING_ARRAY_LAYERS,
//             },
//     };
//
//     VkImageView imageView = VK_NULL_HANDLE;
//     if (vkCreateImageView(this->logicalDevice, &createInfo, nullptr,
//                           &imageView) != VK_SUCCESS) {
//         throw std::runtime_error("failed to create image view!");
//     }
//
//     return imageView;
// }

void VulkanEngine::createImageViews(void) {
    /*
    this->swapChainImageViews.resize(this->swapChainImages.size());

    for (size_t i = 0; i < this->swapChainImages.size(); ++i) {
        // this->swapChainImageViews.at(i) = this->createImageView(
        //     this->swapChainImages.at(i), this->swapChainImageFormat,
        //     VK_IMAGE_ASPECT_COLOR_BIT, 1);

        this->swapChainImageViews.at(i) =
            vxn::vkutils::ImageViewBuilder(this->logicalDevice)
                .image(this->swapChainImages.at(i))
                .format(this->swapChainImageFormat)
                .aspectMask_color()
                .managed_by(this->_swapchainObjects)
                .build();
    }
    */
}

void VulkanEngine::createRenderPass(void) {
    VkAttachmentDescription colorAttachment{};
    colorAttachment = {
        // a single color buffer attachment represented by one of the swap
        // chain images
        .format = this->swapChainImageFormat,
        .samples = this->msaaSamples,

        // clear the framebuffer to black before rendering, store rendered
        // contents in the framebuffer after rendering (so we can put them
        // on
        // the screen!)
        // Note: These apply to the color and depth data.
        .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
        .storeOp = VK_ATTACHMENT_STORE_OP_STORE,

        // not using the stencil buffer
        .stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
        .stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,

        // don't care what layout the image is in before rendering (we're
        // going
        // to clear it)
        .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
        // multisampled images cannot be presented directly, will be
        // resolved
        .finalLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
    };

    VkAttachmentDescription depthAttachment{};
    depthAttachment = {
        // depth buffer attachment
        .format = this->findDepthFormat(),
        .samples = this->msaaSamples,

        // don't need to store, b/c data won't be used after drawing
        .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
        .storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,

        // not using the stencil buffer
        .stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
        .stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,

        // don't care what layout the image is in before rendering (we're
        // going
        // to clear it)
        .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
        // transition to layout suitable for depth image attachment
        .finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,
    };

    VkAttachmentDescription colorAttachmentResolve{};
    colorAttachmentResolve = {
        // multisampled color attachment will be resolved to a regular image
        // with 1 sample per pixel
        .format = this->swapChainImageFormat,
        .samples = VK_SAMPLE_COUNT_1_BIT,

        // no need for explicit clear here, will carry over from above
        .loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
        .storeOp = VK_ATTACHMENT_STORE_OP_STORE,

        // not using the stencil buffer
        .stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
        .stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,

        // this is the image that will actually get presented to the screen!
        .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
        .finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,
    };

    std::array<VkAttachmentDescription, 3> attachments = {
        colorAttachment,
        depthAttachment,
        colorAttachmentResolve,
    };

    // each subpass can reference one or more of the framebuffer attachments
    // associated with a render pass
    VkAttachmentReference colorAttachmentRef{};
    colorAttachmentRef = {
        .attachment = 0,

        // Vulkan will automatically transition the attachment to whatever
        // layout we want when the subpass starts
        .layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
    };

    VkAttachmentReference depthAttachmentRef{};
    depthAttachmentRef = {
        .attachment = 1,
        .layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,
    };

    VkAttachmentReference colorAttachmentResolveRef{};
    colorAttachmentResolveRef = {
        .attachment = 2,
        .layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
    };

    VkSubpassDescription subpass{};
    subpass = {
        // could also be a compute or raytracing pass, etc.
        .pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS,

        .colorAttachmentCount = 1,
        .pColorAttachments = &colorAttachmentRef,
        .pResolveAttachments = &colorAttachmentResolveRef,

        // can only reference a single depth+stencil attachment
        .pDepthStencilAttachment = &depthAttachmentRef,
    };

    // dependency to control when (implicit) image layout transition at the
    // start of the render pass occurs
    VkSubpassDependency dependency{};
    dependency = {
        // refers to implicit subpass before/after the render pass
        .srcSubpass = VK_SUBPASS_EXTERNAL,
        .dstSubpass = 0,

        // wait to write to the color attachment until the swap chain is
        // finished reading from the image
        // also wait to write to the depth attachment until the early
        // fragment
        // tests (want to avoid a conflict between the write-clear load op
        // and
        // the layout transition)
        .srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT |
                        VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT,
        .dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT |
                        VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT,
        .srcAccessMask = 0,
        .dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT |
                         VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
    };

    // finally, create the actual render pass
    VkRenderPassCreateInfo renderPassInfo{};
    renderPassInfo = {
        .sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO,

        .attachmentCount = static_cast<uint32_t>(attachments.size()),
        .pAttachments = attachments.data(),
        .subpassCount = 1,
        .pSubpasses = &subpass,
        .dependencyCount = 1,
        .pDependencies = &dependency,
    };

    if (vkCreateRenderPass(this->logicalDevice, &renderPassInfo, nullptr,
                           &this->renderPass) != VK_SUCCESS) {
        throw std::runtime_error("failed to create render pass!");
    }

    // this->register_deletor(std::bind(vkDestroyRenderPass,
    // this->logicalDevice,
    //                                  this->renderPass, VK_NULL_HANDLE),
    //                        this->deletors);
}

VkShaderModule
VulkanEngine::createShaderModule(const std::vector<std::byte>& code) {
    VkShaderModuleCreateInfo createInfo{};
    createInfo = {
        .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,

        // size specified in bytes, buffer viewed as uint32_t*
        .codeSize = code.size(),
        .pCode = reinterpret_cast<const uint32_t*>(code.data()),
    };

    VkShaderModule shaderModule = VK_NULL_HANDLE;
    if (vkCreateShaderModule(this->logicalDevice, &createInfo, nullptr,
                             &shaderModule) != VK_SUCCESS) {
        throw std::runtime_error("failed to create shader module!");
    }

    return shaderModule;
}

void VulkanEngine::createDescriptorSetLayout(void) {
    VkDescriptorSetLayoutBinding uboLayoutBinding{};
    uboLayoutBinding = {
        .binding = 0,
        .descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
        // shader could access an array of UBOs
        .descriptorCount = 1,
        .stageFlags = VK_SHADER_STAGE_VERTEX_BIT,
        .pImmutableSamplers = nullptr, // optional
    };

    VkDescriptorSetLayoutBinding samplerLayoutBinding{};
    samplerLayoutBinding = {
        .binding = 1,
        .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
        .descriptorCount = 1,
        .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT,
        .pImmutableSamplers = nullptr,
    };

    std::array<VkDescriptorSetLayoutBinding, 2> bindings = {
        uboLayoutBinding, samplerLayoutBinding};

    // all bindings are combined into one layout
    VkDescriptorSetLayoutCreateInfo layoutInfo{};
    layoutInfo = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,

        // simply an array of the bindings
        .bindingCount = static_cast<uint32_t>(bindings.size()),
        .pBindings = bindings.data(),
    };

    if (vkCreateDescriptorSetLayout(this->logicalDevice, &layoutInfo, nullptr,
                                    &descriptorSetLayout) != VK_SUCCESS) {
        throw std::runtime_error("failed to create descriptor set layout!");
    }

    // this->register_deletor(std::bind(vkDestroyDescriptorSetLayout,
    //                                  this->logicalDevice,
    //                                  this->descriptorSetLayout,
    //                                  VK_NULL_HANDLE),
    //                        this->deletors);
}

void VulkanEngine::createGraphicsPipeline(void) {
    //    /* ---------------------------- */
    //    /* Programmable Pipeline Stages */
    //    /* ---------------------------- */
    //
    //    // load the bytecode of the two shaders
    //    const auto vertShaderCode =
    //    vxn::utils::slurp_bytes(VERTEX_SHADER_FILE),
    //               fragShaderCode =
    //               vxn::utils::slurp_bytes(FRAGMENT_SHADER_FILE);
    //
    //    std::cout << "\nSize of vertex shader:\t" << vertShaderCode.size()
    //    << "B\n"
    //              << "Size of fragment shader:\t" << fragShaderCode.size()
    //              << "B\n";
    //
    //    // wrap bytecode in shader modules
    //    const auto vertShaderModule =
    //    this->createShaderModule(vertShaderCode),
    //               fragShaderModule =
    //               this->createShaderModule(fragShaderCode);
    //
    //    // configure shader pipeline stages
    //    VkPipelineShaderStageCreateInfo shaderStages[] = {
    //        VkPipelineShaderStageCreateInfo{
    //            .sType =
    //            VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
    //            .pNext = VK_NULL_HANDLE,
    //            .flags = 0,
    //
    //            .stage = VK_SHADER_STAGE_VERTEX_BIT,
    //
    //            // shader module and entry point
    //            .module = vertShaderModule,
    //            .pName = "main",
    //
    //            .pSpecializationInfo = VK_NULL_HANDLE,
    //        },
    //
    //        VkPipelineShaderStageCreateInfo{
    //            .sType =
    //            VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
    //            .pNext = VK_NULL_HANDLE,
    //            .flags = 0,
    //
    //            .stage = VK_SHADER_STAGE_FRAGMENT_BIT,
    //
    //            // shader module and entry point
    //            .module = fragShaderModule,
    //            .pName = "main",
    //
    //            .pSpecializationInfo = VK_NULL_HANDLE,
    //        },
    //    };
    //
    //    /* ------------------------------ */
    //    /* Fixed-Function Pipeline Stages */
    //    /* ------------------------------ */
    //
    //    // Dynamic State
    //    // these config values will be ignored, and we're required to set
    //    them at
    //    // drawing time
    //    const std::array<VkDynamicState, 2> dynamicStates = {
    //        VK_DYNAMIC_STATE_VIEWPORT,
    //        VK_DYNAMIC_STATE_SCISSOR,
    //    };
    //
    //    VkPipelineDynamicStateCreateInfo dynamicState{};
    //    dynamicState = {
    //        .sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO,
    //        .dynamicStateCount =
    //        static_cast<uint32_t>(dynamicStates.size()), .pDynamicStates =
    //        dynamicStates.data(),
    //    };
    //
    //    // Vertex Input
    //    // describes the format of vertex data
    //    auto bindingDescription = Vertex::getBindingDescription();
    //    auto attributeDescriptions = Vertex::getAttributeDescriptions();
    //
    //    VkPipelineVertexInputStateCreateInfo vertexInputInfo{};
    //    vertexInputInfo = {
    //        .sType =
    //        VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,
    //
    //        // Bindings: spacing between data and whether the data is
    //        per-vertex or
    //        // per-instance
    //        .vertexBindingDescriptionCount = 1,
    //        .pVertexBindingDescriptions = &bindingDescription,
    //
    //        // Attribute descriptions: types of attributes, which bindings
    //        to load
    //        // them from and at what offset
    //        .vertexAttributeDescriptionCount =
    //            static_cast<uint32_t>(attributeDescriptions.size()),
    //        .pVertexAttributeDescriptions = attributeDescriptions.data(),
    //    };
    //
    //    // Input Assembly
    //    // describes what kind of geometry will be drawn
    //    VkPipelineInputAssemblyStateCreateInfo inputAssembly{};
    //    inputAssembly = {
    //        .sType =
    //        VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
    //
    //        // every three vertices is a separate triangle
    //        .topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,
    //
    //        // would allow splitting _STRIP topologies w/ special index
    //        0xFFFF, etc. .primitiveRestartEnable = VK_FALSE,
    //    };
    //
    //    // Viewports and Scissors
    //    // describes the region of the framebuffer output will be rendered
    //    to
    //    /* VkViewport viewport{};
    // viewport = {
    //        // viewport is usually just the entire framebuffer
    //        .x = 0.f,
    //        .y = 0.f,
    //        .width = static_cast<float>(this->swapChainExtent.width),
    //        .height = static_cast<float>(this->swapChainExtent.height),
    //
    //        .minDepth = 0.f,
    //        .maxDepth = 1.f,
    //    };
    //
    //    VkRect2D scissor{};
    // scissor = {
    //        .offset = {0, 0},
    //        .extent = this->swapChainExtent,
    //    }; */
    //
    //    VkPipelineViewportStateCreateInfo viewportState{};
    //    viewportState = {
    //        .sType =
    //        VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
    //        // w/ dynamic state, we ~only~ need to set counts, actual
    //        setup would
    //        // occur at drawing time
    //        // note: some GPUs allow multiple viewports/scissors, so those
    //        members
    //        // accept arrays
    //        .viewportCount = 1,
    //        //.pViewports = &viewport,
    //        .scissorCount = 1,
    //        //.pScissors = &scissor,
    //    };
    //
    //    // Rasterizer
    //    // creates fragments and performs depth testing, face culling, and
    //    the
    //    // scissor test
    //    VkPipelineRasterizationStateCreateInfo rasterizer{};
    //    rasterizer = {
    //        .sType =
    //        VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
    //
    //        // would clamp fragments to near/far clip plane instead of
    //        discarding
    //        // them
    //        .depthClampEnable = VK_FALSE,
    //
    //        // would disable the rasterizer stage entirely
    //        .rasterizerDiscardEnable = VK_FALSE,
    //
    //        // fill polygon areas with fragments, as opposed to just edges
    //        or
    //        // vertices
    //        .polygonMode = VK_POLYGON_MODE_LINE,
    //
    //        // which faces are fronts, which to cull
    //        .cullMode = VK_CULL_MODE_BACK_BIT,
    //        // had to flip y-axis in projection matrix, vertices drawn
    //        anticlockwise .frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE,
    //
    //        // depth-biasing is built-in now!!
    //        .depthBiasEnable = VK_FALSE,
    //        .depthBiasConstantFactor = 0.f, // optional
    //        .depthBiasClamp = 0.f,          // optional
    //        .depthBiasSlopeFactor = 0.f,    // optional
    //
    //        // thickness of lines in terms of fragments
    //        .lineWidth = 1.f,
    //    };
    //
    //    // Multisampling
    //    // combines fragment shader results (colors) of multiple triangles
    //    that
    //    // rasterize to the same pixel
    //    // Note: Requires enabling a GPU feature
    //    VkPipelineMultisampleStateCreateInfo multisampling{};
    //    multisampling = {
    //        .sType =
    //        VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
    //
    //        .rasterizationSamples = this->msaaSamples,
    //        //.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT,
    //        .sampleShadingEnable = VK_TRUE,
    //        // min fraction for sample-rate shading (closer to 1 is
    //        smoother) .minSampleShading = .2f, .pSampleMask = nullptr, //
    //        optional .alphaToCoverageEnable = VK_FALSE, // optional
    //        .alphaToOneEnable = VK_FALSE,      // optional
    //    };
    //
    //    // Depth and Stencil Testing
    //    // if using a depth and/or stencil buffer, need to configure it
    //    here VkPipelineDepthStencilStateCreateInfo depthStencilTest{};
    //    depthStencilTest = {
    //        .sType =
    //        VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO,
    //
    //        // compare fragments to contents of depth buffer
    //        .depthTestEnable = VK_TRUE,
    //        // update depth buffer contents after performing depth test
    //        .depthWriteEnable = VK_TRUE,
    //
    //        // conventional depth test (lower == closer)
    //        .depthCompareOp = VK_COMPARE_OP_LESS,
    //
    //        // would let you only keep a sub-range of the full [0, 1]
    //        depth range .depthBoundsTestEnable = VK_FALSE,
    //
    //        .stencilTestEnable = VK_FALSE,
    //        .front = {}, // optional
    //        .back = {},  // optional
    //
    //        // see depth bounds test above
    //        .minDepthBounds = 0.f, // optional
    //        .maxDepthBounds = 1.f, // optional
    //    };
    //
    //    // Color Blending
    //    // determines how colors output by the fragment shader are
    //    combined with the
    //    // color already in the framebuffer (fragments map to the same
    //    pixel)
    //
    //    // this one contains the configuration per-framebuffer
    //    VkPipelineColorBlendAttachmentState colorBlendAttachment{};
    //    colorBlendAttachment = {
    //        // pass fragment shader result through unmodified (overwrite)
    //        .blendEnable = VK_FALSE,
    //
    //        // parameters for blend operation
    //        // (src factor * src color) <blend op> (dst factor * dst
    //        color) .srcColorBlendFactor = VK_BLEND_FACTOR_ONE,  //
    //        optional .dstColorBlendFactor = VK_BLEND_FACTOR_ZERO, //
    //        optional .colorBlendOp = VK_BLEND_OP_ADD,             //
    //        optional
    //
    //        // parameters for alpha blend
    //        .srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE,  // optional
    //        .dstAlphaBlendFactor = VK_BLEND_FACTOR_ZERO, // optional
    //        .alphaBlendOp = VK_BLEND_OP_ADD,             // optional
    //
    //        // regardless of whether blending is turned on, the final
    //        color is AND'd
    //        // with this color mask channel as a final step
    //        .colorWriteMask = VK_COLOR_COMPONENT_R_BIT |
    //        VK_COLOR_COMPONENT_G_BIT |
    //                          VK_COLOR_COMPONENT_B_BIT |
    //                          VK_COLOR_COMPONENT_A_BIT,
    //    };
    //
    //    // for alpha blending
    //    /* VkPipelineColorBlendAttachmentState colorBlendAttachment{};
    // colorBlendAttachment = {
    //        // perform blending operation described above
    //        .blendEnable = VK_TRUE,
    //
    //        .srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA,
    //        .dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
    //        .colorBlendOp = VK_BLEND_OP_ADD,
    //
    //        .srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE,
    //        .dstAlphaBlendFactor = VK_BLEND_FACTOR_ZERO,
    //        .alphaBlendOp = VK_BLEND_OP_ADD,
    //
    //        .colorWriteMask = VK_COLOR_COMPONENT_R_BIT |
    //        VK_COLOR_COMPONENT_G_BIT |
    //                          VK_COLOR_COMPONENT_B_BIT |
    //                          VK_COLOR_COMPONENT_A_BIT,
    //    }; */
    //
    //    // this one reference the entire AoS for all the framebuffers
    //    VkPipelineColorBlendStateCreateInfo colorBlending{};
    //    colorBlending = {
    //        .sType =
    //        VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
    //
    //        // combine old + new color using bitwise op
    //        // Note: This automatically DISABLES blending!
    //        .logicOpEnable = VK_FALSE,
    //        .logicOp = VK_LOGIC_OP_COPY, // optional
    //
    //        .attachmentCount = 1,
    //        .pAttachments = &colorBlendAttachment,
    //
    //        // these constants can be accessed from the color blend
    //        attachment via
    //        // certain values of the VkBlendFactor enum (e.g.,
    //        // VK_BLEND_FACTOR_CONSTANT_COLOR)
    //        .blendConstants = {0.f},
    //        // designated initializers don't really work in C++ D:
    //        //.blendConstants[0] = 0.f, // R_c (optional)
    //        //.blendConstants[1] = 0.f, // G_c (optional)
    //        //.blendConstants[2] = 0.f, // B_c (optional)
    //        //.blendConstants[3] = 0.f, // A_c (optional)
    //    };
    //
    //    // Pipeline Layout
    //    // describes uniforms, push constants that will be passed to
    //    shaders VkPipelineLayoutCreateInfo pipelineLayoutInfo{};
    //    pipelineLayoutInfo = {
    //        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
    //
    //        .setLayoutCount = 1,
    //        .pSetLayouts = &this->descriptorSetLayout,
    //
    //        // no push constants for now
    //        .pushConstantRangeCount = 0,    // optional
    //        .pPushConstantRanges = nullptr, // optional
    //    };
    //
    //    if (vkCreatePipelineLayout(this->logicalDevice,
    //    &pipelineLayoutInfo,
    //                               nullptr, &this->pipelineLayout) !=
    //                               VK_SUCCESS) {
    //        throw std::runtime_error("failed to create pipeline layout!");
    //    }
    //
    //    /* ----------------- */
    //    /* The Full Pipeline */
    //    /* ----------------- */
    //
    //    VkGraphicsPipelineCreateInfo pipelineInfo{};
    //    pipelineInfo = {
    //        .sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
    //
    //        // programmable stages
    //        .stageCount = 2,
    //        .pStages = shaderStages,
    //
    //        // fixed-function stages
    //        .pVertexInputState = &vertexInputInfo,
    //        .pInputAssemblyState = &inputAssembly,
    //        .pViewportState = &viewportState,
    //        .pRasterizationState = &rasterizer,
    //        .pMultisampleState = &multisampling,
    //        .pDepthStencilState = &depthStencilTest,
    //        .pColorBlendState = &colorBlending,
    //        .pDynamicState = &dynamicState,
    //
    //        // pipeline layout
    //        .layout = this->pipelineLayout,
    //
    //        // render passes / subpasses
    //        .renderPass = this->renderPass,
    //        .subpass = 0, // index
    //
    //        // can create new pipeline as derivative of existing one
    //        .basePipelineHandle = VK_NULL_HANDLE, // optional
    //        .basePipelineIndex = -1,              // optional
    //    };
    //
    //    if (vkCreateGraphicsPipelines(this->logicalDevice, VK_NULL_HANDLE,
    //    1,
    //                                  &pipelineInfo, nullptr,
    //                                  &this->graphicsPipeline) !=
    //                                  VK_SUCCESS)
    //                                  {
    //        throw std::runtime_error("failed to create graphics
    //        pipeline!");
    //    }
    //
    //    // this->register_deletor(std::bind(vkDestroyPipeline,
    //    this->logicalDevice,
    //    //                                  this->graphicsPipeline,
    //    VK_NULL_HANDLE),
    //    //                        this->deletors);
    //
    //    // we're allowed to delete the shader modules once the pipeline is
    //    created vkDestroyShaderModule(this->logicalDevice,
    //    fragShaderModule, nullptr);
    //    vkDestroyShaderModule(this->logicalDevice, vertShaderModule,
    //    nullptr);
}

void VulkanEngine::createFramebuffers(void) {
    //    // one framebuffer per image view
    //    this->swapChainFramebuffers.resize(swapChainImageViews.size());
    //
    //    for (std::size_t i = 0; i < this->swapChainImageViews.size(); ++i) {
    //        // same order as attachment descriptions in render pass!!
    //        std::array<VkImageView, 3> attachments = {
    //            this->colorImageView,
    //            this->depthImageView,
    //            this->swapChainImageViews.at(i),
    //        };
    //
    //        VkFramebufferCreateInfo framebufferInfo{};
    //        framebufferInfo = {
    //            .sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO,
    //
    //            // which render pass is this framebuffer compatible with
    //            (same
    //            // number/type of attachments)
    //            .renderPass = this->renderPass,
    //
    //            // these are bound to the attachment descriptions referenced
    //            by
    //            // the render pass
    //            .attachmentCount = static_cast<uint32_t>(attachments.size()),
    //            .pAttachments = attachments.data(),
    //
    //            .width = this->swapChainExtent.width,
    //            .height = this->swapChainExtent.height,
    //            .layers = 1,
    //        };
    //
    //        if (vkCreateFramebuffer(this->logicalDevice, &framebufferInfo,
    //        nullptr,
    //                                &this->swapChainFramebuffers.at(i)) !=
    //            VK_SUCCESS) {
    //            throw std::runtime_error("failed to create framebuffer!");
    //        }
    //    }
}

void VulkanEngine::transitionImageLayout(const VkImage& image,
                                         const VkFormat& format,
                                         const VkImageLayout& oldLayout,
                                         const VkImageLayout& newLayout,
                                         const uint32_t mipLevels) {
    //    auto commandBuffer =
    //        this->beginSingleTimeCommands(this->graphicsCommandPool);
    //
    //    /* -- Set Up Image Memory Barrier -- */
    //
    //    VkImageMemoryBarrier barrier{};
    //    barrier = {
    //        .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
    //
    //        .srcAccessMask = VK_ACCESS_NONE, // see below
    //        .dstAccessMask = VK_ACCESS_NONE, // see below
    //
    //        .oldLayout = oldLayout,
    //        .newLayout = newLayout,
    //
    //        // barrier can also be used to transfer queue family ownership
    //        when
    //        // VK_SHARING_MODE_EXCLUSIVE is used
    //        .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
    //        .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
    //
    //        // which image is affected, and which part of the image
    //        .image = image,
    //        .subresourceRange =
    //            {
    //                // could be color, depth, stencil, metadata, etc.
    //                .aspectMask = VK_IMAGE_ASPECT_NONE, // see below
    //                .baseMipLevel = 0,
    //                .levelCount = mipLevels,
    //                .baseArrayLayer = 0,
    //                .layerCount = 1,
    //            },
    //    };
    //
    //    // choose correct subresource aspect based on the new layout
    //    if (newLayout == VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL)
    //    {
    //        barrier.subresourceRange.aspectMask =
    //        VK_IMAGE_ASPECT_DEPTH_BIT;
    //
    //        if (VulkanEngine::hasStencilComponent(format)) {
    //            barrier.subresourceRange.aspectMask |=
    //            VK_IMAGE_ASPECT_STENCIL_BIT;
    //        }
    //    } else {
    //        barrier.subresourceRange.aspectMask =
    //        VK_IMAGE_ASPECT_COLOR_BIT;
    //    }
    //
    //    /* -- Determine Access Masks and Pipeline Stages Based on Layouts
    //    --
    //    */
    //
    //    VkPipelineStageFlags srcStage = VK_PIPELINE_STAGE_NONE,
    //                         dstStage = VK_PIPELINE_STAGE_NONE;
    //
    //    if (oldLayout == VK_IMAGE_LAYOUT_UNDEFINED &&
    //        newLayout == VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL) {
    //        // transfer writes that don't need to wait on anything
    //        barrier.srcAccessMask = VK_ACCESS_NONE;
    //        barrier.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    //
    //        srcStage = VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT;
    //        dstStage = VK_PIPELINE_STAGE_TRANSFER_BIT;
    //    } else if (oldLayout == VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL &&
    //               newLayout == VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL)
    //               {
    //        // shader reads should wait on transfer writes
    //        barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    //        barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
    //
    //        srcStage = VK_PIPELINE_STAGE_TRANSFER_BIT;
    //        dstStage = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
    //    } else if (oldLayout == VK_IMAGE_LAYOUT_UNDEFINED &&
    //               newLayout ==
    //               VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL) {
    //        barrier.srcAccessMask = VK_ACCESS_NONE;
    //        barrier.dstAccessMask =
    //        VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT |
    //                                VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
    //
    //        srcStage = VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT;
    //        dstStage = VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
    //    } else {
    //        throw std::invalid_argument("unsupported layout transition!");
    //    }
    //
    //    vkCmdPipelineBarrier(commandBuffer, srcStage, dstStage, 0, 0,
    //    nullptr, 0,
    //                         nullptr, 1, &barrier);
    //
    //    this->endSingleTimeCommands(commandBuffer,
    //    this->graphicsCommandPool,
    //                                this->graphicsQueue);
}

void VulkanEngine::generateMipmaps(const VkImage& image,
                                   const VkFormat& imageFormat,
                                   const int32_t texWidth,
                                   const int32_t texHeight,
                                   const uint32_t mipLevels) {
    //    // check if image format supports linear blitting
    //    VkFormatProperties formatProperties;
    //    vkGetPhysicalDeviceFormatProperties(this->physicalDevice,
    //    imageFormat,
    //                                        &formatProperties);
    //
    //    if (!(formatProperties.optimalTilingFeatures &
    //          VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT)) {
    //        throw std::runtime_error(
    //            "texture image format does not support linear blitting!");
    //    }
    //
    //    /* -- Set Up Image Memory Barrier for Transitions -- */
    //
    //    // we'll reuse this barrier (and most of its initial values) for
    //    each
    //    // transition
    //    VkImageMemoryBarrier2 barrier{};
    //    barrier = {
    //        .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
    //
    //        // stage and access masks vary by mip level (see below)
    //
    //        .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
    //        .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
    //
    //        .image = image,
    //        .subresourceRange =
    //            {
    //                .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
    //
    //                // base mip level varies in loop below
    //                .levelCount = 1,
    //
    //                .baseArrayLayer = 0,
    //                .layerCount = VK_REMAINING_ARRAY_LAYERS,
    //            },
    //    };
    //
    //    VkDependencyInfo depInfo{};
    //    depInfo = {
    //        .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
    //
    //        .imageMemoryBarrierCount = 1,
    //        .pImageMemoryBarriers = &barrier,
    //    };
    //
    //    /* -- Begin Recording -- */
    //
    //    // vkCmdBlitImage is considered a transfer operation, but must be
    //    submitted
    //    // to a queue with graphics capability
    //    auto commandBuffer =
    //        this->beginSingleTimeCommands(this->graphicsCommandPool);
    //
    //    int32_t mipWidth = texWidth, mipHeight = texHeight;
    //
    //    for (uint32_t i = 1; i < mipLevels; ++i) {
    //        /* -- Transition Previous Level to Transfer Source -- */
    //
    //        // wait for transfer writes to finish (either from initial
    //        // buffer-to-image copy or from previous blit command)
    //        barrier.srcStageMask = VK_PIPELINE_STAGE_2_TRANSFER_BIT;
    //        barrier.srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT;
    //
    //        barrier.dstStageMask = VK_PIPELINE_STAGE_2_TRANSFER_BIT;
    //        barrier.dstAccessMask = VK_ACCESS_2_TRANSFER_READ_BIT;
    //
    //        barrier.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    //        barrier.newLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
    //
    //        barrier.subresourceRange.baseMipLevel = i - 1;
    //
    //        vkCmdPipelineBarrier2(commandBuffer, &depInfo);
    //
    //        /* --  Blit From Previous Level to Current -- */
    //
    //        VkImageBlit blit{};
    //        blit = {
    //            .srcSubresource =
    //                {
    //                    .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
    //                    .mipLevel = i - 1,
    //                    .baseArrayLayer = 0,
    //                    .layerCount = 1,
    //                },
    //            .srcOffsets =
    //                {
    //                    // note the Z-coordinate going from 0 to 1
    //                    // (2D images have a depth of 1)
    //                    {0, 0, 0},
    //                    {mipWidth, mipHeight, 1},
    //                },
    //
    //            .dstSubresource =
    //                {
    //                    .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
    //                    .mipLevel = i,
    //                    .baseArrayLayer = 0,
    //                    .layerCount = 1,
    //                },
    //            .dstOffsets =
    //                {
    //                    {0, 0, 0},
    //                    // each mip level half the size of previous, avoid
    //                    0
    //                    // dimensions
    //                    {std::max(mipWidth / 2, 1), std::max(mipHeight /
    //                    2, 1), 1},
    //                },
    //        };
    //
    //        vkCmdBlitImage(
    //            commandBuffer, image,
    //            VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, image,
    //            VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &blit,
    //            VK_FILTER_LINEAR);
    //
    //        /* -- Transition Previous Level to Shader Source -- */
    //
    //        // wait on transfer reads
    //        barrier.srcStageMask = VK_PIPELINE_STAGE_2_TRANSFER_BIT;
    //        barrier.srcAccessMask = VK_ACCESS_2_TRANSFER_READ_BIT;
    //
    //        barrier.dstStageMask =
    //        VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT; barrier.dstAccessMask
    //        = VK_ACCESS_2_SHADER_READ_BIT;
    //
    //        barrier.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
    //        barrier.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    //
    //        barrier.subresourceRange.baseMipLevel = i - 1;
    //
    //        vkCmdPipelineBarrier2(commandBuffer, &depInfo);
    //
    //        // halve the next mip level size
    //        // Note: For non-square images, once the smaller dimension
    //        reaches 1, it
    //        // should remain there for all remaining mip levels.
    //        mipWidth = std::max(mipWidth / 2, 1);
    //        mipHeight = std::max(mipHeight / 2, 1);
    //    }
    //
    //    /* -- Transition Very Last Level to Shader Source -- */
    //
    //    // wait on transfer writes
    //    barrier.srcStageMask = VK_PIPELINE_STAGE_2_TRANSFER_BIT;
    //    barrier.srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT;
    //
    //    barrier.dstStageMask = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
    //    barrier.dstAccessMask = VK_ACCESS_2_SHADER_READ_BIT;
    //
    //    barrier.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    //    barrier.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    //
    //    barrier.subresourceRange.baseMipLevel = mipLevels - 1;
    //
    //    vkCmdPipelineBarrier2(commandBuffer, &depInfo);
    //
    //    /* -- Stop Recording -- */
    //
    //    this->endSingleTimeCommands(commandBuffer,
    //    this->graphicsCommandPool,
    //                                this->graphicsQueue);
}

void VulkanEngine::createTextureImage() {
    /* -- Load Image Into an Array of Pixels -- */

    int texWidth = 0, texHeight = 0, texChannels = 0;
    auto pixels = stbi_load(TEXTURE_IMAGE_FILE.c_str(), &texWidth, &texHeight,
                            &texChannels, STBI_rgb_alpha);
    // 4 bytes per pixel (RGBA)
    const VkDeviceSize imageSize = texWidth * texHeight * 4;

    if (!pixels) {
        throw std::runtime_error("failed to load texture image!");
    }

    // determine mip levels for this texture
    // Note: +1 so that original image has a mip level.
    this->textureMipLevels = static_cast<uint32_t>(std::floor(
                                 std::log2(std::max(texWidth, texHeight)))) +
                             1;

    /* -- Copy Pixels to Host-Visible Staging Buffer -- */

    const auto stagingBuffer =
        vkutils::BufferBuilder(this->allocator)
            .size(imageSize)
            .usage(VK_BUFFER_USAGE_TRANSFER_SRC_BIT)
            .alloc_flags(VMA_ALLOCATION_CREATE_MAPPED_BIT)
            .memory_usage(VMA_MEMORY_USAGE_CPU_TO_GPU)
            .build();

    memcpy(stagingBuffer.allocationInfo.pMappedData, pixels, imageSize);
    vmaFlushAllocation(this->allocator, stagingBuffer.allocation,
                       stagingBuffer.allocationInfo.offset,
                       stagingBuffer.allocationInfo.size);

    // clean up after stb
    stbi_image_free(pixels);
    pixels = nullptr;

    /* -- Create Image Object Backed by Device-Local Memory -- */

    const VkExtent3D texExtent = {
        .width = static_cast<uint32_t>(texWidth),
        .height = static_cast<uint32_t>(texHeight),
        .depth = 1,
    };

    this->textureImage =
        vkutils::ImageBuilder(this->allocator)
            .extent(texExtent)
            .format(VK_FORMAT_R8G8B8A8_SRGB)
            .usage(VK_IMAGE_USAGE_TRANSFER_SRC_BIT |
                   VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT)
            .share_concurrent({this->queueFamilies.graphicsFamily.value(),
                               this->queueFamilies.transferFamily.value()})
            .memory_usage(VMA_MEMORY_USAGE_GPU_ONLY)
            .managed_by(this->_globalObjects)
            .build();

    // TODO: Add functionality to ImageBuilder to create view automatically.
    this->textureImage.imageView =
        vkutils::ImageViewBuilder(this->logicalDevice)
            .allocatedImage(this->textureImage)
            .aspect_color()
            .managed_by(this->_globalObjects)
            .build();

    /* -- Copy Staging Buffer to Texture Image -- */

    this->immediate_submit(
        vkutils::CommandType::TRANSFER_CMD,
        [texture = this->textureImage,
         buffer = stagingBuffer.buffer](VkCommandBuffer const cmdBuffer) {
            vkutils::transition_image_layout(
                cmdBuffer, texture.image, texture.format,
                VK_IMAGE_LAYOUT_UNDEFINED,
                VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);

            vkutils::copy_buffer_to_image(cmdBuffer, buffer, texture.image,
                                          texture.extent);
        });

    // final transition to prepare image for shader access
    // submit to graphics queue b/c of shader pipeline stage mask
    this->immediate_submit(
        vkutils::CommandType::GRAPHICS_CMD,
        [texture = this->textureImage](VkCommandBuffer const cmdBuffer) {
            vkutils::transition_image_layout(
                cmdBuffer, texture.image, texture.format,
                VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        });

    /* -- Generate Mipmaps -- */

    // Transitioned to VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL during
    // mipmap generation!

    // this->generateMipmaps(this->textureImage, VK_FORMAT_R8G8B8A8_SRGB,
    // texWidth,
    //                       texHeight, this->textureMipLevels);

    /* -- Clean Up Staging Buffer -- */

    vmaDestroyBuffer(this->allocator, stagingBuffer.buffer,
                     stagingBuffer.allocation);
}

void VulkanEngine::createTextureSampler(void) {
    // need to know device capabilities
    VkPhysicalDeviceProperties properties;
    vkGetPhysicalDeviceProperties(this->physicalDevice, &properties);

    // specifies all filters and transformations to apply
    VkSamplerCreateInfo samplerInfo{};
    samplerInfo = {
        .sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,

        // filters for over- and undersampling
        // only options are nearest and linear
        .magFilter = VK_FILTER_LINEAR,
        .minFilter = VK_FILTER_LINEAR,

        // LOD is used to select two mip levels to be sampled, results
        // linearlly blended
        .mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR,

        // transformation mode for sampling outside texture boundaries
        .addressModeU = VK_SAMPLER_ADDRESS_MODE_REPEAT,
        .addressModeV = VK_SAMPLER_ADDRESS_MODE_REPEAT,
        .addressModeW = VK_SAMPLER_ADDRESS_MODE_REPEAT,

        // allows us to force offset the chosen LOD
        .mipLodBias = 0.f, // optional

        // anisotropic filtering for handling undersampling at oblique
        // angles
        .anisotropyEnable = VK_TRUE,
        .maxAnisotropy = properties.limits.maxSamplerAnisotropy,

        // if enabled, texels first compared to a value, result used in
        // filtering operations
        .compareEnable = VK_FALSE,
        .compareOp = VK_COMPARE_OP_ALWAYS,

        .minLod = 0.f, // optional
        //.maxLod = static_cast<float>(this->textureMipLevels),
        .maxLod = 1,

        // color used for clamp-to-border transformation
        // can be black, white, or transparent, float or int
        .borderColor = VK_BORDER_COLOR_INT_OPAQUE_BLACK,

        // almost always use normalized [0, 1) coordinates
        .unnormalizedCoordinates = VK_FALSE,
    };

    VK_CHECK(vkCreateSampler(this->logicalDevice, &samplerInfo, nullptr,
                             &this->textureSampler));
}

void VulkanEngine::createCommandPools(void) {
    const auto graphicsPoolInfo = vxn::vkutils::command_pool_create_info(
        this->queueFamilies.graphicsFamily.value(),
        VK_COMMAND_POOL_CREATE_TRANSIENT_BIT);

    // one global graphics pool
    if (vkCreateCommandPool(this->logicalDevice, &graphicsPoolInfo, nullptr,
                            &this->_immGraphicsCommandPool) != VK_SUCCESS) {
        throw std::runtime_error("failed to create graphics command pool!");
    }

    const auto framePoolInfo = vxn::vkutils::command_pool_create_info(
        this->queueFamilies.graphicsFamily.value(),
        VK_COMMAND_POOL_CREATE_TRANSIENT_BIT |
            VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT);

    // separate graphics pool per frame in flight, since command buffers
    // allocated from a single pool cannot be used concurrently on different
    // threads
    for (auto& pool : this->frameCommandPools) {
        if (vkCreateCommandPool(this->logicalDevice, &framePoolInfo, nullptr,
                                &pool) != VK_SUCCESS) {
            throw std::runtime_error("failed to create graphics command pool!");
        }
    }

    // also create pool for transfer commands
    const auto transferPoolInfo = vxn::vkutils::command_pool_create_info(
        this->queueFamilies.transferFamily.value(),
        VK_COMMAND_POOL_CREATE_TRANSIENT_BIT);

    if (vkCreateCommandPool(this->logicalDevice, &transferPoolInfo, nullptr,
                            &this->_immTransferCommandPool) != VK_SUCCESS) {
        throw std::runtime_error("failed to create transfer command pool!");
    }
}

VkFormat
VulkanEngine::findSupportedFormat(const std::vector<VkFormat>& candidates,
                                  const VkImageTiling& tiling,
                                  const VkFormatFeatureFlags& features) {
    for (const auto& format : candidates) {
        VkFormatProperties props;
        vkGetPhysicalDeviceFormatProperties(this->physicalDevice, format,
                                            &props);

        // check use cases that are supported with the selected tiling mode
        if ((tiling == VK_IMAGE_TILING_LINEAR &&
             (props.linearTilingFeatures & features) == features) ||
            (tiling == VK_IMAGE_TILING_OPTIMAL &&
             (props.optimalTilingFeatures & features) == features)) {
            return format;
        }
    }

    throw std::runtime_error("failed to find supported format!");
}

VkFormat VulkanEngine::findDepthFormat(void) {
    // format must have a depth component, use optimal tiling, and support
    // being used as a depth attachment
    return this->findSupportedFormat(
        {VK_FORMAT_D32_SFLOAT, VK_FORMAT_D32_SFLOAT_S8_UINT,
         VK_FORMAT_D24_UNORM_S8_UINT},
        VK_IMAGE_TILING_OPTIMAL,
        VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT);
}

bool VulkanEngine::hasStencilComponent(const VkFormat& format) {
    return format == VK_FORMAT_D32_SFLOAT_S8_UINT ||
           format == VK_FORMAT_D24_UNORM_S8_UINT;
}

void VulkanEngine::createColorResources(void) {
    /*
    const auto colorFormat = this->swapChainImageFormat;

    // same as swap chain images, but with multiple samples
    this->createImage(
        this->swapChainExtent.width, this->swapChainExtent.height, 1,
        this->msaaSamples, colorFormat, VK_IMAGE_TILING_OPTIMAL,
        VK_IMAGE_USAGE_TRANSIENT_ATTACHMENT_BIT |
            VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT,
        VK_SHARING_MODE_EXCLUSIVE,
    {this->queueFamilies.graphicsFamily.value()},
        VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, this->colorImage,
        this->colorImageMemory);
    this->colorImageView = this->createImageView(this->colorImage,
    colorFormat, VK_IMAGE_ASPECT_COLOR_BIT, 1);
    */
}

void VulkanEngine::createDepthResources(void) {
    /*
    // find a suitable format for the depth image
    const auto depthFormat = this->findDepthFormat();

    // same resolution as the color attachment, usage that allows use as a
    depth
    // attachment, optimal tiling, and device-local memory
    this->createImage(
        this->swapChainExtent.width, this->swapChainExtent.height, 1,
        this->msaaSamples, depthFormat, VK_IMAGE_TILING_OPTIMAL,
        VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,
    VK_SHARING_MODE_EXCLUSIVE, {this->queueFamilies.graphicsFamily.value()},
        VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, this->depthImage,
        this->depthImageMemory);
    this->depthImageView = this->createImageView(this->depthImage,
    depthFormat, VK_IMAGE_ASPECT_DEPTH_BIT, 1);

    // not really necessary, as we handle this in the render pass on loads
    // this->transitionImageLayout(
    //    this->depthImage, depthFormat, VK_IMAGE_LAYOUT_UNDEFINED,
    //    VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL, 1);

    const auto commandBuffer =
        this->beginSingleTimeCommands(this->graphicsCommandPool);

    vxn::vkutils::transition_image_layout(
        commandBuffer, this->depthImage, depthFormat,
    VK_IMAGE_LAYOUT_UNDEFINED,
        VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL);

    this->endSingleTimeCommands(commandBuffer, this->graphicsCommandPool,
                                this->graphicsQueue);
    */
}

uint32_t VulkanEngine::findMemoryType(const uint32_t typeFilter,
                                      const VkMemoryPropertyFlags& properties) {
    // query available types of memory
    VkPhysicalDeviceMemoryProperties memProperties;
    vkGetPhysicalDeviceMemoryProperties(this->physicalDevice, &memProperties);

    // find index of suitable memory type
    for (uint32_t i = 0; i < memProperties.memoryTypeCount; ++i) {
        if (typeFilter & (1 << i) &&
            (memProperties.memoryTypes[i].propertyFlags & properties) ==
                properties) {
            return i;
        }
    }

    throw std::runtime_error("failed to find suitable memory type!");
}

void VulkanEngine::copy_buffer_to_buffer(const VkCommandBuffer commandBuffer,
                                         const VkBuffer dstBuffer,
                                         const VkBuffer srcBuffer,
                                         const VkDeviceSize size,
                                         const VkDeviceSize srcOffset /*= 0*/,
                                         const VkDeviceSize dstOffset /*= 0*/) {
    VkBufferCopy copyRegion{};
    copyRegion = {
        .srcOffset = srcOffset,
        .dstOffset = dstOffset,
        .size = size,
    };

    vkCmdCopyBuffer(commandBuffer, srcBuffer, dstBuffer, 1, &copyRegion);
}

void VulkanEngine::loadModel(const std::filesystem::path& file) {
    if (!this->_loadedScenes.contains(file)) {
        this->_loadedScenes[file] =
            this->_sceneLoader.loadGLTF(this, file).value_or(nullptr);
    }

    if (!this->_loadedScenes.at(file)) {
        throw std::runtime_error(std::format(
            "Failed to load or cache glTF file: {}", file.string()));
    }

    this->_currentScene = this->_loadedScenes.at(file);

    // const auto meshes = SceneLoader::load_gltf_from_file(
    //     file,
    //     [this](const std::span<const uint32_t> indices,
    //            const std::span<const vkutils::Vertex> vertices)
    //         -> vkutils::GPUMeshBuffers {
    //         return this->upload_mesh(indices, vertices);
    //     });
    //
    // if (!meshes.has_value()) {
    //     throw std::runtime_error("Failed to load glTF meshes!");
    // }
    //
    // this->_testMeshes = meshes.value();
    // this->_meshLoaded = true;
    //
    // // put meshes in nodes
    // this->_loadedNodes.clear();
    // for (const auto& mesh : this->_testMeshes) {
    //     auto newNode = std::make_shared<sg::MeshNode>();
    //
    //     newNode->set_mesh(mesh);
    //     newNode->setModelTransform(glm::mat4(1.f));
    //
    //     // multiple surfaces can refer to the same material, hence the
    //     pointers for (auto& surface : newNode->get_mesh()->surfaces) {
    //         surface.material = std::make_shared<vkutils::MaterialInstance>(
    //             this->_defaultMaterial);
    //     }
    //
    //     // we don't want ownership of this node, give it to the hashmap
    //     this->_loadedNodes[mesh->name] = std::move(newNode);
    // }
}

auto VulkanEngine::_loadObj(const std::string_view file) -> void {
    const std::filesystem::path fpath(file);
    if (fpath.empty() || !std::filesystem::exists(fpath) ||
        std::filesystem::is_directory(fpath) ||
        std::filesystem::is_empty(fpath)) {
        throw std::runtime_error(
            std::format("Empty or incompatible OBJ file {}", fpath.string()));
    }

    /* -- Load Data From File -- */

    tinyobj::attrib_t attrib;
    std::vector<tinyobj::shape_t> shapes;
    std::vector<tinyobj::material_t> materials;
    std::string warn, err;

    // this function automatically triangulates all faces
    if (!tinyobj::LoadObj(&attrib, &shapes, &materials, &warn, &err,
                          fpath.c_str())) {
        throw std::runtime_error(warn + err);
    }

    /* -- Combine All Faces Into a Single Model -- */

    std::vector<uint32_t> indices;
    std::vector<vkutils::Vertex> vertices;

    indices.reserve(shapes.size() * 3);

    // use hash map to optimize vertex/index buffer
    std::unordered_map<vkutils::Vertex, uint32_t> uniqueVertices;

    for (const auto& shape : shapes) {
        for (const auto& [vertex_index, normal_index, texcoord_index] :
             shape.mesh.indices) {
            vkutils::Vertex vtx = {
                .pos =
                    {
                        // vertex array given as flat array, multiply index by 3
                        attrib.vertices.at(3 * vertex_index + 0),
                        attrib.vertices.at(3 * vertex_index + 1),
                        attrib.vertices.at(3 * vertex_index + 2),
                    },
                .uv_x = attrib.texcoords.at(2 * texcoord_index + 0),
                .normal =
                    {
                        attrib.normals.at(3 * normal_index + 0),
                        attrib.normals.at(3 * normal_index + 1),
                        attrib.normals.at(3 * normal_index + 2),
                    },
                // OBJ assumes 0 is bottom of image, Vulkan assumes opposite;
                // flip vertical component
                .uv_y = 1.f - attrib.texcoords.at(2 * texcoord_index + 1),
                .color = {1.f, 1.f, 1.f, 1.f},
            };

            // only store unique vertices
            if (!uniqueVertices.contains(vtx)) {
                uniqueVertices[vtx] = static_cast<uint32_t>(vertices.size());
                vertices.push_back(vtx);
            }

            indices.push_back(uniqueVertices.at(vtx));
        }
    }

    vkutils::Mesh newMesh = {
        .name = fpath.stem(),
        .buffers = this->upload_mesh(indices, vertices),
    };
    newMesh.surfaces.push_back(vkutils::Surface{
        .count = static_cast<std::uint32_t>(indices.size()),
    });

    this->_loadedObjects.insert_or_assign(fpath, newMesh);
}

void VulkanEngine::_loadEnvironmentMap(const std::filesystem::path& file) {
    if (file.empty() || !std::filesystem::exists(file) ||
        std::filesystem::is_directory(file) ||
        std::filesystem::is_empty(file)) {
        std::print(std::cerr, "Empty or incompatible environment map file {}",
                   file.string());
        return;
    }

    if (this->_environmentMaps.contains(file)) {
        // std::print(std::clog, "Loading cached environment map {}", file);
        return;
    }

    // handles deleting the (HUGE!) HDRi texture when this function ends
    vkutils::ObjectManager texMngr;

    // the HDRi is used as a sampled image descriptor
    const auto textureHDR =
        vkutils::TextureBuilder(
            this->logicalDevice, this->physicalDevice, this->allocator,
            [this]<typename T0, typename T1>(T0&& type, T1&& cmdBuffer) {
                this->immediate_submit(std::forward<T0>(type),
                                       std::forward<T1>(cmdBuffer));
            },
            this->queueFamilies)
            .managed_by(this->_globalObjects)
            .from_file(file)
            .format(this->_HDRiFormat)
            .managed_by(texMngr)
            .build();
    vkutils::DescriptorWriter writer;
    writer.write_image(1, textureHDR.imageView, VK_NULL_HANDLE,
                       VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                       VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE);

    // we render into some fresh environment cubemaps
    vkutils::EnvironmentMapHDR envMap = {
        .radiance =
            vkutils::ImageBuilder(this->allocator)
                .extent(this->_HDRCubemapExtent)
                .format(this->_HDRCubemapFormat)
                .mipLevels(vkutils::calc_mip_levels(this->_HDRCubemapExtent))
                .arrayLayers(6) // cubemap!
                .flags(VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT)
                // used as both input and output
                .usage(VK_IMAGE_USAGE_TRANSFER_SRC_BIT |
                       VK_IMAGE_USAGE_TRANSFER_DST_BIT |
                       VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_SAMPLED_BIT)
                .memory_usage(VMA_MEMORY_USAGE_GPU_ONLY)
                .managed_by(this->_globalObjects)
                .build(),
        .diffuseIrradiance =
            vkutils::ImageBuilder(this->allocator)
                .extent(this->_HDRIrradianceExtent)
                .format(this->_HDRCubemapFormat)
                .arrayLayers(6) // cubemap!
                .flags(VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT)
                // used as both input and output
                .usage(VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_SAMPLED_BIT)
                .memory_usage(VMA_MEMORY_USAGE_GPU_ONLY)
                .managed_by(this->_globalObjects)
                .build(),
        .specularRoughness =
            vkutils::ImageBuilder(this->allocator)
                .extent(this->_HDRSpecularRoughnessExtent)
                .format(this->_HDRCubemapFormat)
                // hard-coded number of mips
                .mipLevels(this->_HDRSpecularRoughnessMips)
                .arrayLayers(6) // cubemap!
                .flags(VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT)
                // used as both input and output
                .usage(VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_SAMPLED_BIT)
                .memory_usage(VMA_MEMORY_USAGE_GPU_ONLY)
                .managed_by(this->_globalObjects)
                .build(),
    };

    // careful to generate cube views for each image!
    envMap.radiance.imageView = vkutils::ImageViewBuilder(this->logicalDevice)
                                    .allocatedImage(envMap.radiance)
                                    .aspect_color()
                                    .managed_by(this->_globalObjects)
                                    .viewType(VK_IMAGE_VIEW_TYPE_CUBE)
                                    .build();
    envMap.diffuseIrradiance.imageView =
        vkutils::ImageViewBuilder(this->logicalDevice)
            .allocatedImage(envMap.diffuseIrradiance)
            .aspect_color()
            .managed_by(this->_globalObjects)
            .viewType(VK_IMAGE_VIEW_TYPE_CUBE)
            .build();

    /* -- Pass I: HDRi -> Radiance cubemap conversion -- */

    writer.write_image(2, envMap.radiance.imageView, VK_NULL_HANDLE,
                       VK_IMAGE_LAYOUT_GENERAL,
                       VK_DESCRIPTOR_TYPE_STORAGE_IMAGE);
    writer.update_set(this->logicalDevice, this->_descriptorSetHDRCubemap);

    this->immediate_submit(
        // TODO: Async compute on dedicated queue
        vkutils::CommandType::GRAPHICS_CMD,
        [envMap, cubeFmt = this->_HDRCubemapFormat,
         cubeExt = this->_HDRCubemapExtent, hdrFmt = this->_HDRiFormat,
         hdr2cube = this->_pipelineHDRCubemap,
         set = this->_descriptorSetHDRCubemap](const VkCommandBuffer cmdBuf) {
            vkutils::transition_image_layout(cmdBuf, envMap.radiance.image,
                                             cubeFmt, VK_IMAGE_LAYOUT_UNDEFINED,
                                             VK_IMAGE_LAYOUT_GENERAL);

            vkCmdBindPipeline(cmdBuf, VK_PIPELINE_BIND_POINT_COMPUTE,
                              hdr2cube.pipeline);

            vkCmdBindDescriptorSets(cmdBuf, VK_PIPELINE_BIND_POINT_COMPUTE,
                                    hdr2cube.layout, 0, 1, &set, 0, nullptr);

            vkCmdDispatch(cmdBuf, std::ceil(cubeExt.width / 4.f),
                          std::ceil(cubeExt.height / 4.f), 1);

            // radiance map is going to be used as a texture from here on out
            vkutils::transition_image_layout(
                cmdBuf, envMap.radiance.image, cubeFmt, VK_IMAGE_LAYOUT_GENERAL,
                VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
        });

    this->immediate_submit(
        vkutils::CommandType::GRAPHICS_CMD,
        [radImg = envMap.radiance](VkCommandBuffer const cmdBuf) {
            vkutils::generate_mip_maps(cmdBuf, radImg);
        });

    /* -- Pass II: Diffuse irradiance convolution precomputation -- */

    writer.write_image(1, envMap.radiance.imageView, VK_NULL_HANDLE,
                       VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                       VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE);
    writer.write_image(2, envMap.diffuseIrradiance.imageView, VK_NULL_HANDLE,
                       VK_IMAGE_LAYOUT_GENERAL,
                       VK_DESCRIPTOR_TYPE_STORAGE_IMAGE);
    writer.update_set(this->logicalDevice, this->_descriptorSetHDRCubemap);

    this->immediate_submit(
        // TODO: Async compute on dedicated queue
        vkutils::CommandType::GRAPHICS_CMD,
        [envMap, cubeFmt = this->_HDRCubemapFormat,
         cubeExt = this->_HDRIrradianceExtent,
         convolutionPL = this->_pipelineIrradianceConvolution,
         set = this->_descriptorSetHDRCubemap](const VkCommandBuffer cmdBuf) {
            vkutils::transition_image_layout(
                cmdBuf, envMap.diffuseIrradiance.image, cubeFmt,
                VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL);

            vkCmdBindPipeline(cmdBuf, VK_PIPELINE_BIND_POINT_COMPUTE,
                              convolutionPL.pipeline);

            vkCmdBindDescriptorSets(cmdBuf, VK_PIPELINE_BIND_POINT_COMPUTE,
                                    convolutionPL.layout, 0, 1, &set, 0,
                                    nullptr);

            vkCmdDispatch(cmdBuf, std::ceil(cubeExt.width / 4.f),
                          std::ceil(cubeExt.height / 4.f), 1);

            // irradiance map is going to be used as a texture from here on out
            vkutils::transition_image_layout(
                cmdBuf, envMap.diffuseIrradiance.image, cubeFmt,
                VK_IMAGE_LAYOUT_GENERAL,
                VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        });

    /* -- Pass III: Pre-filtering of specular map, varying roughness -- */

    for (u32 mip = 0; mip < this->_HDRSpecularRoughnessMips; ++mip) {
        envMap.specularRoughness.imageView =
            vkutils::ImageViewBuilder(this->logicalDevice)
                .allocatedImage(envMap.specularRoughness)
                .aspect_color()
                .baseMipLevel(mip)
                .levelCount(1u)
                .managed_by(this->_globalObjects)
                .viewType(VK_IMAGE_VIEW_TYPE_CUBE)
                .build();

        writer.write_image(2, envMap.specularRoughness.imageView,
                           VK_NULL_HANDLE, VK_IMAGE_LAYOUT_GENERAL,
                           VK_DESCRIPTOR_TYPE_STORAGE_IMAGE);
        writer.update_set(this->logicalDevice, this->_descriptorSetHDRCubemap);

        // decrease roughness per mip level
        const f32 roughness = static_cast<f32>(mip) /
                              static_cast<f32>(this->_HDRSpecularRoughnessMips);

        this->immediate_submit(
            vkutils::CommandType::GRAPHICS_CMD,
            [envMap, roughness, mip, cubeFmt = this->_HDRCubemapFormat,
             cubeExt = this->_HDRSpecularRoughnessExtent,
             pl = this->_HDRSpecularRoughnessPL,
             set =
                 this->_descriptorSetHDRCubemap](const VkCommandBuffer cmdBuf) {
                vkutils::transition_image_layout(
                    cmdBuf, envMap.specularRoughness.image, cubeFmt,
                    VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL);

                vkCmdBindPipeline(cmdBuf, VK_PIPELINE_BIND_POINT_COMPUTE,
                                  pl.pipeline);

                vkCmdBindDescriptorSets(cmdBuf, VK_PIPELINE_BIND_POINT_COMPUTE,
                                        pl.layout, 0, 1, &set, 0, nullptr);

                vkCmdPushConstants(cmdBuf, pl.layout,
                                   VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(f32),
                                   &roughness);

                vkCmdDispatch(cmdBuf, std::ceil(cubeExt.width / 4.f),
                              std::ceil(cubeExt.height / 4.f), 1);
            });
    } // mip loop

    this->immediate_submit(vkutils::CommandType::GRAPHICS_CMD,
                           [envMap, cubeFmt = this->_HDRCubemapFormat](
                               VkCommandBuffer const cmdBuf) {
                               // specular map is going to be used as a texture
                               // from here on
                               vkutils::transition_image_layout(
                                   cmdBuf, envMap.specularRoughness.image,
                                   cubeFmt, VK_IMAGE_LAYOUT_GENERAL,
                                   VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
                           });

    envMap.specularRoughness.imageView =
        vkutils::ImageViewBuilder(this->logicalDevice)
            .allocatedImage(envMap.specularRoughness)
            .aspect_color()
            .managed_by(this->_globalObjects)
            .viewType(VK_IMAGE_VIEW_TYPE_CUBE)
            .build();

    /* -- Pass IV: Generating a 2D LUT for the specular BRDF -- */

    // only need to do this once for the whole program
    if (true or this->_HDRSpecularBrdfLUT.image == VK_NULL_HANDLE) {
        this->_HDRSpecularBrdfLUT =
            vkutils::ImageBuilder(this->allocator)
                .extent(this->_HDRSpecularBrdfExtent)
                .format(this->_HDRSpecularBrdfFormat)
                // used as both input and output
                .usage(VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_SAMPLED_BIT)
                .memory_usage(VMA_MEMORY_USAGE_GPU_ONLY)
                .managed_by(this->_globalObjects)
                .build(),
        this->_HDRSpecularBrdfLUT.imageView =
            vkutils::ImageViewBuilder(this->logicalDevice)
                .allocatedImage(this->_HDRSpecularBrdfLUT)
                .aspect_color()
                .managed_by(this->_globalObjects)
                .viewType(VK_IMAGE_VIEW_TYPE_2D)
                .build();

        {
            vkutils::DescriptorWriter brdfWriter;
            brdfWriter.write_image(0, this->_HDRSpecularBrdfLUT.imageView,
                                   VK_NULL_HANDLE, VK_IMAGE_LAYOUT_GENERAL,
                                   VK_DESCRIPTOR_TYPE_STORAGE_IMAGE);
            brdfWriter.update_set(this->logicalDevice,
                                  this->_HDRSpecularBrdfSet);
        }

        this->immediate_submit(
            vkutils::CommandType::GRAPHICS_CMD,
            [img = this->_HDRSpecularBrdfLUT,
             fmt = this->_HDRSpecularBrdfFormat,
             ext = this->_HDRSpecularBrdfExtent, pl = this->_HDRSpecularBrdfPL,
             set = this->_HDRSpecularBrdfSet](const VkCommandBuffer cmdBuf) {
                vkutils::transition_image_layout(cmdBuf, img.image, fmt,
                                                 VK_IMAGE_LAYOUT_UNDEFINED,
                                                 VK_IMAGE_LAYOUT_GENERAL);

                vkCmdBindPipeline(cmdBuf, VK_PIPELINE_BIND_POINT_COMPUTE,
                                  pl.pipeline);

                vkCmdBindDescriptorSets(cmdBuf, VK_PIPELINE_BIND_POINT_COMPUTE,
                                        pl.layout, 0, 1, &set, 0, nullptr);

                vkCmdDispatch(cmdBuf, std::ceil(ext.width / 4.f),
                              std::ceil(ext.height / 4.f), 1);

                // BRDF LUT is going to be used as a texture from here on out
                vkutils::transition_image_layout(
                    cmdBuf, img.image, fmt, VK_IMAGE_LAYOUT_GENERAL,
                    VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
            });
    }

    this->_environmentMaps.insert_or_assign(file, envMap);
} // namespace vxn

void VulkanEngine::createVertexBuffer(void) {
    //    VkDeviceSize bufferSize = sizeof(vertices.at(0)) *
    //    vertices.size();
    //
    //    /* -- Use Host-Visible Buffer for Staging -- */
    //
    //    VkBuffer stagingBuffer;
    //    VkDeviceMemory stagingBufferMemory;
    //    this->createBuffer(bufferSize, VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
    //                       VK_SHARING_MODE_EXCLUSIVE,
    //                       {this->queueFamilies.transferFamily.value()},
    //                       // w/o coherent memory, would need to flush
    //                       after write VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT
    //                       |
    //                           VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
    //                       stagingBuffer, stagingBufferMemory);
    //
    //    /* -- Map and Fill Staging Buffer Memory -- */
    //
    //    void* data;
    //    vkMapMemory(this->logicalDevice, stagingBufferMemory, 0,
    //    bufferSize, 0,
    //                &data);
    //    memcpy(data, vertices.data(),
    //    static_cast<std::size_t>(bufferSize));
    //    vkUnmapMemory(this->logicalDevice, stagingBufferMemory);
    //
    //    /* -- Use Device-Local Buffer for Vertices -- */
    //
    //    this->createBuffer(bufferSize,
    //                       VK_BUFFER_USAGE_TRANSFER_DST_BIT |
    //                           VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,
    //                       VK_SHARING_MODE_CONCURRENT,
    //                       {this->queueFamilies.transferFamily.value(),
    //                        this->queueFamilies.graphicsFamily.value()},
    //                       VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
    //                       this->vertexBuffer, this->vertexBufferMemory);
    //
    //    copyBuffer(stagingBuffer, this->vertexBuffer, bufferSize);
    //
    //    /* -- Clean Up Staging Buffer -- */
    //
    //    vkDestroyBuffer(this->logicalDevice, stagingBuffer, nullptr);
    //    vkFreeMemory(this->logicalDevice, stagingBufferMemory, nullptr);
}

void VulkanEngine::createIndexBuffer() {
    constexpr std::array<uint32_t, 6> indicesData = {0, 1, 2, 3, 4, 5};
    constexpr VkDeviceSize idxBufferSize =
        indicesData.size() * sizeof(uint32_t);

    this->_gridIndices = vkutils::BufferBuilder(this->allocator)
                             .size(idxBufferSize)
                             .usage(VK_BUFFER_USAGE_INDEX_BUFFER_BIT |
                                    VK_BUFFER_USAGE_TRANSFER_DST_BIT)
                             .alloc_flags(VMA_ALLOCATION_CREATE_MAPPED_BIT)
                             .managed_by(this->_globalObjects)
                             .build();

    /* -- Copy to staging buffer and upload -- */

    const vkutils::AllocatedBuffer stagingBuffer =
        vkutils::BufferBuilder(this->allocator)
            .size(idxBufferSize)
            .usage(VK_BUFFER_USAGE_TRANSFER_SRC_BIT)
            .alloc_flags(VMA_ALLOCATION_CREATE_MAPPED_BIT)
            .memory_usage(VMA_MEMORY_USAGE_CPU_ONLY)
            .build();

    memcpy(stagingBuffer.allocationInfo.pMappedData, indicesData.data(),
           idxBufferSize);
    vmaFlushAllocation(this->allocator, stagingBuffer.allocation,
                       stagingBuffer.allocationInfo.offset,
                       stagingBuffer.allocationInfo.size);

    this->immediate_submit(
        vkutils::CommandType::TRANSFER_CMD, [&](VkCommandBuffer commandBuffer) {
            VkBufferCopy copyRegion = {
                .size = idxBufferSize,
            };

            vkCmdCopyBuffer(commandBuffer, stagingBuffer.buffer,
                            this->_gridIndices.buffer, 1, &copyRegion);
        });

    // immediate submit blocks; safe to destroy staging buffer
    vmaDestroyBuffer(this->allocator, stagingBuffer.buffer,
                     stagingBuffer.allocation);
}

void VulkanEngine::createUniformBuffers(void) {
    //    VkDeviceSize bufferSize = sizeof(UniformBufferObject);
    //
    //    // one buffer per frame in flight
    //    // this->uniformBuffers.resize(MAX_FRAMES_IN_FLIGHT);
    //    // this->uniformBuffersMemory.resize(MAX_FRAMES_IN_FLIGHT);
    //    // this->uniformBuffersMapped.resize(MAX_FRAMES_IN_FLIGHT);
    //
    //    // create, map buffer memory
    //    for (std::size_t i = 0; i < MAX_FRAMES_IN_FLIGHT; ++i) {
    //        this->createBuffer(bufferSize,
    //        VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
    //                           VK_SHARING_MODE_EXCLUSIVE,
    //                           {this->queueFamilies.graphicsFamily.value()},
    //                           VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
    //                               VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
    //                           this->uniformBuffers.at(i),
    //                           this->uniformBuffersMemory.at(i));
    //
    //        // buffers use persistent mapping (stay mapped for program
    //        lifetime) vkMapMemory(this->logicalDevice,
    //        this->uniformBuffersMemory.at(i), 0,
    //                    bufferSize, 0, &this->uniformBuffersMapped.at(i));
    //    }
}

void VulkanEngine::createDescriptorPool(void) {
    // which descriptor types will sets have, and how many of them?
    std::array<VkDescriptorPoolSize, 2> poolSizes = {
        VkDescriptorPoolSize{
            .type = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
            .descriptorCount = MAX_FRAMES_IN_FLIGHT,
        },
        VkDescriptorPoolSize{
            .type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
            .descriptorCount = MAX_FRAMES_IN_FLIGHT,
        },
    };

    VkDescriptorPoolCreateInfo poolInfo{};
    poolInfo = {
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,

        // max number of descriptor sets that may be allocated
        .maxSets = MAX_FRAMES_IN_FLIGHT,

        // max number of individual descriptors available
        .poolSizeCount = static_cast<uint32_t>(poolSizes.size()),
        .pPoolSizes = poolSizes.data(),
    };

    if (vkCreateDescriptorPool(this->logicalDevice, &poolInfo, nullptr,
                               &this->descriptorPool) != VK_SUCCESS) {
        throw std::runtime_error("failed to create descriptor pool!");
    }
}

void VulkanEngine::createDescriptorSets(void) {
    //    /* -- Define, Allocate Descriptor Sets -- */
    //
    //    // will need one descriptor set per frame in flight
    //    std::vector<VkDescriptorSetLayout> layouts(MAX_FRAMES_IN_FLIGHT,
    //                                               this->descriptorSetLayout);
    //
    //    VkDescriptorSetAllocateInfo allocInfo{};
    //    allocInfo = {
    //        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
    //
    //        .descriptorPool = this->descriptorPool,
    //        .descriptorSetCount = MAX_FRAMES_IN_FLIGHT,
    //        .pSetLayouts = layouts.data(),
    //    };
    //
    //    // allocate, store handles
    //    // this->descriptorSets.resize(MAX_FRAMES_IN_FLIGHT);
    //    if (vkAllocateDescriptorSets(this->logicalDevice, &allocInfo,
    //                                 this->descriptorSets.data()) !=
    //                                 VK_SUCCESS) {
    //        throw std::runtime_error("failed to allocate descriptor
    //        sets!");
    //    }
    //
    //    /* -- Configure Descriptors -- */
    //
    //    for (std::size_t i = 0; i < MAX_FRAMES_IN_FLIGHT; ++i) {
    //        // specifies buffer and region w/in it that contains
    //        descriptor data VkDescriptorBufferInfo bufferInfo{};
    //        bufferInfo = {
    //            .buffer = this->uniformBuffers.at(i),
    //            .offset = 0,
    //            .range = sizeof(UniformBufferObject),
    //            // since we're overwriting the whole buffer, could do this
    //            //.range = VK_WHOLE_SIZE,
    //        };
    //
    //        // create combined image sampler by binding a sampler to an
    //        actual image
    //        // view
    //        VkDescriptorImageInfo imageInfo{};
    //        imageInfo = {
    //            .sampler = this->textureSampler,
    //            .imageView = this->textureImageView,
    //            .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
    //        };
    //
    //        // specifies configurations for descriptors
    //        std::array<VkWriteDescriptorSet, 2> descriptorWrites = {
    //            VkWriteDescriptorSet{
    //                .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
    //
    //                .dstSet = this->descriptorSets.at(i),
    //                .dstBinding = 0,
    //
    //                // remember, descriptors can be arrays
    //                .dstArrayElement = 0,
    //
    //                // possible to update multiple descriptors at once in
    //                an array .descriptorCount = 1, .descriptorType =
    //                VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
    //
    //                // only use one of the three, based on descriptorType
    //                .pImageInfo = nullptr, // optional
    //                .pBufferInfo = &bufferInfo,
    //                .pTexelBufferView = nullptr, // optional
    //            },
    //            VkWriteDescriptorSet{
    //                .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
    //
    //                .dstSet = this->descriptorSets.at(i),
    //                .dstBinding = 1,
    //
    //                .dstArrayElement = 0,
    //
    //                .descriptorCount = 1,
    //                .descriptorType =
    //                VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
    //
    //                .pImageInfo = &imageInfo,
    //                .pBufferInfo = nullptr,
    //                .pTexelBufferView = nullptr,
    //            },
    //        };
    //
    //        // configure the descriptor
    //        vkUpdateDescriptorSets(this->logicalDevice,
    //                               static_cast<uint32_t>(descriptorWrites.size()),
    //                               descriptorWrites.data(), 0, nullptr);
    //    }
}

void VulkanEngine::createCommandBuffers(void) {
    // per-frame graphics buffers
    for (std::size_t i = 0; i < MAX_FRAMES_IN_FLIGHT; ++i) {
        const auto allocInfo = vxn::vkutils::command_buffer_allocate_info(
            this->frameCommandPools.at(i));

        if (vkAllocateCommandBuffers(this->logicalDevice, &allocInfo,
                                     &this->commandBuffers.at(i)) !=
            VK_SUCCESS) {
            throw std::runtime_error("failed to allocate command buffer!");
        }
    }
}

void VulkanEngine::recordCommandBuffer(const VkCommandBuffer& commandBuffer,
                                       const uint32_t imageIndex) {
    // /* -- Begin Recording -- */
    //
    // // VkCommandBufferBeginInfo beginInfo{};
    // // beginInfo = {
    // //     .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
    //
    // //    // can control when the command buffer can be
    // //    re-recorded/re-submitted .flags = 0, // optional
    //
    // //    // which state to inherit from calling primary command buffer
    // //    // (only relevant for secondary command buffers)
    // //    .pInheritanceInfo = nullptr, // optional
    // //};
    //
    // const auto beginInfo = vxn::vkutils::command_buffer_begin_info(
    //     VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT);
    //
    // // put the command buffer in the recording state
    // if (vkBeginCommandBuffer(commandBuffer, &beginInfo) != VK_SUCCESS) {
    //     throw std::runtime_error("failed to begin recording command
    //     buffer!");
    // }
    //
    // /* -- Start Render Pass -- */
    //
    // std::array<VkClearValue, 2> clearValues = {
    //     VkClearValue{
    //         // grey clear for color atachment
    //         .color = {{0.5f, 0.5f, 0.5f, 1.f}},
    //     },
    //     VkClearValue{
    //         // furthest possible depth (at far view plane) clear depth
    //         // attachment
    //         .depthStencil = {1.f, 0},
    //     },
    // };
    //
    // VkRenderPassBeginInfo renderPassInfo{};
    // renderPassInfo = {
    //     .sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,
    //
    //     // render pass and attachments to bind
    //     .renderPass = this->renderPass,
    //     .framebuffer = this->swapChainFramebuffers.at(imageIndex),
    //
    //     // define render area (where shader loads/stores will take place)
    //     // pixels outside this region will have undefined values
    //     .renderArea =
    //         {
    //             .offset = {0, 0},
    //             .extent = this->swapChainExtent,
    //         },
    //
    //     // clear vals used for VK_ATTACHMENT_LOAD_OP_CLEAR
    //     .clearValueCount = static_cast<uint32_t>(clearValues.size()),
    //     .pClearValues = clearValues.data(),
    // };
    //
    // vkCmdBeginRenderPass(commandBuffer, &renderPassInfo,
    //                      VK_SUBPASS_CONTENTS_INLINE);
    //
    // /* -- Begin Drawing -- */
    //
    // // bind the graphics pipeline
    // vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
    //                   this->graphicsPipeline);
    //
    // // we're using dynamic state for viewport and scissor, so those need to
    // // be setup now at draw time
    //
    // // describes the region of the framebuffer output will be rendered to
    // VkViewport viewport{};
    // viewport = {
    //     // viewport is usually just the entire framebuffer
    //     .x = 0.f,
    //     .y = 0.f,
    //     .width = static_cast<float>(this->swapChainExtent.width),
    //     .height = static_cast<float>(this->swapChainExtent.height),
    //
    //     .minDepth = 0.f,
    //     .maxDepth = 1.f,
    // };
    // vkCmdSetViewport(commandBuffer, 0, 1, &viewport);
    //
    // VkRect2D scissor{};
    // scissor = {
    //     .offset = {0, 0},
    //     .extent = this->swapChainExtent,
    // };
    // vkCmdSetScissor(commandBuffer, 0, 1, &scissor);
    //
    // // bind vertex, index buffers
    // VkBuffer vertexBuffers[] = {this->vertexBuffer};
    // VkDeviceSize offsets[] = {0};
    // vkCmdBindVertexBuffers(commandBuffer, 0, 1, vertexBuffers, offsets);
    //
    // vkCmdBindIndexBuffer(commandBuffer, indexBuffer, 0,
    // VK_INDEX_TYPE_UINT32);
    //
    // // bind descriptor set to descriptor in shader
    // vkCmdBindDescriptorSets(
    //     commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, this->pipelineLayout,
    //     0, 1, &this->descriptorSets.at(this->get_current_frame()), 0,
    //     nullptr);
    //
    // // issue the draw command
    // // params: vertexCount, instanceCount, firstVertex, firstInstance
    // // vkCmdDraw(commandBuffer, static_cast<uint32_t>(vertices.size()), 1,
    // // 0, 0); params: indexCount, instanceCount, firstIndex, vertexOffset,
    // // firstInstance
    // vkCmdDrawIndexed(commandBuffer, static_cast<uint32_t>(indices.size()), 1,
    // 0,
    //                  0, 0);
    //
    // /* -- End Render Pass -- */
    //
    // vkCmdEndRenderPass(commandBuffer);
    //
    // /* -- End Recording -- */
    //
    // // draw commands don't return anything, have to check for errors at end
    // if (vkEndCommandBuffer(commandBuffer) != VK_SUCCESS) {
    //     throw std::runtime_error("failed to record command buffers!");
    // }
}

void VulkanEngine::recordDynamicCommandBuffer(
    const VkCommandBuffer commandBuffer, const uint32_t imageIndex) {
    /* -- Begin Recording -- */

    const auto beginInfo = vkutils::command_buffer_begin_info(
        VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT);

    // put the command buffer in the recording state
    if (vkBeginCommandBuffer(commandBuffer, &beginInfo) != VK_SUCCESS) {
        throw std::runtime_error("failed to begin recording command buffer!");
    }

    /* -- Transition Staging Image Layouts for Rendering -- */

    vkutils::transition_image_layout(
        commandBuffer, this->stagingImage.image, this->stagingImage.format,
        VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);

    /* -- Begin Drawing -- */

    // begin a render pass attached to our staging image
    VkRenderingAttachmentInfo colorAttachment = {
        .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,

        .imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,

        .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
        .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
        .clearValue = {.color = {0.f, 0.f, 0.f, 1.f}},
    };

    // do not do resolve op if we're not using MSAA
    if (this->msaaSamples == VK_SAMPLE_COUNT_1_BIT) {
        colorAttachment.imageView = this->stagingImage.imageView;
    } else {
        colorAttachment.imageView = this->getColorAttachment().imageView;

        colorAttachment.resolveMode = VK_RESOLVE_MODE_AVERAGE_BIT;
        colorAttachment.resolveImageView = this->stagingImage.imageView;
        colorAttachment.resolveImageLayout =
            VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    }

    const VkRenderingAttachmentInfo depthAttachment = {
        .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,

        .imageView = this->getDepthAttachment().imageView,
        .imageLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL,

        .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
        .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
        .clearValue = {.depthStencil = {.depth = 0.f}},
    };

    const VkRenderingInfo renderInfo = {
        .sType = VK_STRUCTURE_TYPE_RENDERING_INFO,

        .renderArea =
            {
                .extent = this->_drawExtent,
            },
        .layerCount = 1,

        .colorAttachmentCount = 1,
        .pColorAttachments = &colorAttachment,
        .pDepthAttachment = &depthAttachment,
    };
    vkCmdBeginRendering(commandBuffer, &renderInfo);

    const VkViewport viewport = {
        .width = static_cast<float>(this->_drawExtent.width),
        .height = static_cast<float>(this->_drawExtent.height),

        .minDepth = 0.f,
        .maxDepth = 1.f,
    };
    vkCmdSetViewport(commandBuffer, 0, 1, &viewport);

    const VkRect2D scissor = {
        .extent =
            {
                .width = this->_drawExtent.width,
                .height = this->_drawExtent.height,
            },
    };
    vkCmdSetScissor(commandBuffer, 0, 1, &scissor);

    { // dynamically choose MSAA sample count
        const auto func = reinterpret_cast<PFN_vkCmdSetRasterizationSamplesEXT>(
            vkGetInstanceProcAddr(instance, "vkCmdSetRasterizationSamplesEXT"));
        func(commandBuffer, this->msaaSamples);
    }

    this->_draw_geometry(commandBuffer);

    if (this->_drawGrid) {
        this->_draw_grid(commandBuffer);
    }

    vkCmdEndRendering(commandBuffer);

    /* -- Copy Staging Image to Swapchain -- */

    // // transition layouts for transfer op
    // vkutils::transition_image_layout(commandBuffer, this->stagingImage.image,
    //                                  this->stagingImage.format,
    //                                  VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
    //                                  VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    // vkutils::transition_image_layout(
    //     commandBuffer, this->swapChainImages.at(imageIndex),
    //     this->swapChainImageFormat, VK_IMAGE_LAYOUT_UNDEFINED,
    //     VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    //
    // vkutils::copy_image_to_image(
    //     commandBuffer, this->stagingImage.image, this->_drawExtent,
    //     this->swapChainImages.at(imageIndex), this->swapChainExtent);

    /* -- Transition to color attachment, draw GUI */

    vkutils::transition_image_layout(commandBuffer, this->stagingImage.image,
                                     this->stagingImage.format,
                                     VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                                     VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);

    vkutils::transition_image_layout(
        commandBuffer, this->swapChainImages.at(imageIndex),
        this->swapChainImageFormat, VK_IMAGE_LAYOUT_UNDEFINED,
        VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);

    this->_draw_imgui(commandBuffer, this->swapChainImageViews.at(imageIndex));

    /* -- Transition Image Layout for Presentation -- */

    vkutils::transition_image_layout(
        commandBuffer, this->swapChainImages.at(imageIndex),
        this->swapChainImageFormat, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
        VK_IMAGE_LAYOUT_PRESENT_SRC_KHR);

    /* -- End Recording -- */

    // draw commands don't return anything, have to check for errors at end
    if (vkEndCommandBuffer(commandBuffer) != VK_SUCCESS) {
        throw std::runtime_error("failed to record command buffers!");
    }
}

void VulkanEngine::createSyncObjects(void) {
    const auto semaphoreInfo = vxn::vkutils::semaphore_create_info();

    // start in signaled state so that the first frame doesn't wait
    // indefinitely
    const auto fenceInfo =
        vxn::vkutils::fence_create_info(VK_FENCE_CREATE_SIGNALED_BIT);

    for (std::size_t i = 0; i < MAX_FRAMES_IN_FLIGHT; ++i) {
        if (vkCreateSemaphore(this->logicalDevice, &semaphoreInfo, nullptr,
                              &this->imageAvailableSemaphores.at(i)) !=
                VK_SUCCESS ||
            vkCreateSemaphore(this->logicalDevice, &semaphoreInfo, nullptr,
                              &this->renderFinishedSemaphores.at(i)) !=
                VK_SUCCESS ||
            vkCreateFence(this->logicalDevice, &fenceInfo, nullptr,
                          &this->inFlightFences.at(i)) != VK_SUCCESS) {
            throw std::runtime_error("failed to create semaphores!");
        }
    }

    // fence used for immediate commands
    if (vkCreateFence(this->logicalDevice, &fenceInfo, nullptr,
                      &this->_immFence) != VK_SUCCESS) {
        throw std::runtime_error("failed to create fence!");
    }
}

void VulkanEngine::updateUniformBuffer(const uint32_t currentimage) {
    // calculate time in seconds since rendering has started
    static auto startTime = std::chrono::high_resolution_clock::now();

    auto currentTime = std::chrono::high_resolution_clock::now();
    const float time =
        std::chrono::duration<float, std::chrono::seconds::period>(currentTime -
                                                                   startTime)
            .count();

    UniformBufferObject ubo = {
        // rotate about the z-axis at 90 degrees per second
        //.model = glm::rotate(glm::mat4(1.f), time * glm::radians(90.f),
        //                     glm::vec3(0.f, 0.f, 1.f)),
        .model = glm::mat4(1.f),

        // camera above, looking down at 45 degree angle
        //.view = glm::lookAt(glm::vec3(2.f), glm::vec3(0.f),
        //                    glm::vec3(0.f, 0.f, 1.f)),
        .view = this->_camera->getViewTransform(),

        // 45 degree vFOV
        .proj = glm::perspective(glm::radians(45.f),
                                 this->_viewportExt.width /
                                     static_cast<float>(_viewportExt.height),
                                 0.1f, 1000.f),
    };

    // Vulkan clip space has inverted Y and half Z
    const glm::mat4 clip(1.f, 0.f, 0.f, 0.f, 0.f, -1.f, 0.f, 0.f, 0.f, 0.f,
                         0.5f, 0.f, 0.f, 0.f, 0.5f, 1.f);

    // compensate for flipped y-coordinate from OpenGL -> Vulkan
    // ubo.proj[1][1] *= -1;
    ubo.proj = clip * ubo.proj;

    memcpy(this->uniformBuffersMapped.at(this->get_current_frame()), &ubo,
           sizeof(ubo));
}

vkutils::GPUDrawPushConstants VulkanEngine::_update_push_constants() const {
    const auto model = glm::scale(glm::mat4(1.f), glm::vec3(this->_modelScale));
    const auto view = this->_camera->getViewTransform();
    // const auto view =
    //     glm::lookAt(glm::vec3(35.f, 20.f, -35.f), glm::vec3(0.f, 1.f, 0.f),
    //                 glm::vec3(0.f, 1.f, 0.f));
    auto proj =
        glm::perspective(glm::radians(45.f),
                         this->_viewportExt.width /
                             static_cast<float>(this->_viewportExt.height),
                         1e4f, 1e-1f);

    proj[1][1] *= -1;

    // Vulkan clip space has inverted Y and half Z
    // compensate for flipped y-coordinate from OpenGL -> Vulkan
    // constexpr auto clip = glm::mat4{
    //     {1.f, 0.f, 0.f, 0.f},
    //     {0.f, -1.f, 0.f, 0.f},
    //     {0.f, 0.f, 0.5f, 0.f},
    //     {0.f, 0.f, 0.5f, 1.f},
    // };

    return {
        .modelTransform = proj * view * model,
        // .vertexBufferAddress = this->_loadedModel.vertexBufferAddress,
        .vertexBufferAddress =
            this->_testMeshes.at(0)->buffers.vertexBufferAddress,
    };
}

vkutils::GridPushConstants VulkanEngine::_grid_push_constants() const {
    constexpr float near = 1'000.f;
    constexpr float far = 0.1f;

    const auto view = this->_camera->getViewTransform();
    const auto proj = this->_camera->getProjTransform(
        this->_viewportExt.width, this->_viewportExt.height);

    return {
        .viewMtx = view,
        .projMtx = proj,
        .nearPlane = near,
        .farPlane = far,
    };
}

void VulkanEngine::_draw_imgui(const VkCommandBuffer commandBuffer,
                               const VkImageView target) {
    /* -- Attach to provided color target -- */

    VkRenderingAttachmentInfo colorAttachment{};
    colorAttachment = {
        .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,

        .imageView = target,
        .imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,

        // we want to draw GUI on _top_ of rendered geometry
        .loadOp = VK_ATTACHMENT_LOAD_OP_LOAD,
        .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
    };

    VkRenderingInfo renderInfo{};
    renderInfo = {
        .sType = VK_STRUCTURE_TYPE_RENDERING_INFO,

        .renderArea =
            {
                .extent = this->swapChainExtent,
            },
        .layerCount = 1,

        .colorAttachmentCount = 1,
        .pColorAttachments = &colorAttachment,
    };

    /* -- Render out GUI elements -- */

    vkCmdBeginRendering(commandBuffer, &renderInfo);
    ImGui_ImplVulkan_RenderDrawData(ImGui::GetDrawData(), commandBuffer);
    vkCmdEndRendering(commandBuffer);
}

// void VulkanEngine::_draw_background(const VkCommandBuffer commandBuffer) {
//     // select background effect to choose pipeline
//     const auto effect =
//         this->_backgroundEffects.at(this->_currentBackgroundEffect);
//
//     // bind gradient drawing compute pipeline
//     vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_COMPUTE,
//                       effect.pipeline);
//
//     // bind descriptor set referencing the staging image
//     vkCmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_COMPUTE,
//                             effect.layout, 0, 1,
//                             &this->_stagingImageDescriptorSet, 0, nullptr);
//
//     vkCmdPushConstants(commandBuffer, effect.layout,
//                        VK_SHADER_STAGE_COMPUTE_BIT, 0,
//                        sizeof(ComputePushConstants), &effect.data);
//
//     // execute compute pipeline dispatch
//     // we are using 16x16 workgroup size, hence the division
//     vkCmdDispatch(commandBuffer,
//                   std::ceil(this->stagingImage.extent.width / 16.f),
//                   std::ceil(this->stagingImage.extent.height / 16.f), 1);
// }

auto VulkanEngine::_draw_geometry(VkCommandBuffer const commandBuffer) -> void {
    // reset counters, start clock
    const auto startTime = std::chrono::system_clock::now();
    this->_engineStats.drawcallCount = 0;
    this->_engineStats.triangleCount = 0;

    /* -- Dynamically allocate UBO buffer and descriptor set -- */

    // allocate new uniform buffer for scene data
    // TODO: Would be better to create these buffers once instead of every frame
    const auto sceneDataBuffer =
        vkutils::BufferBuilder(this->allocator)
            .size(sizeof(this->_sceneDataUBO))
            .usage(VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT)
            .alloc_flags(VMA_ALLOCATION_CREATE_MAPPED_BIT)
            .memory_usage(VMA_MEMORY_USAGE_CPU_TO_GPU)
            .managed_by(this->perFrameObjects.at(this->get_current_frame()))
            .build();

    // write the buffer
    memcpy(sceneDataBuffer.allocationInfo.pMappedData, &this->_sceneDataUBO,
           sizeof(this->_sceneDataUBO));
    vmaFlushAllocation(this->allocator, sceneDataBuffer.allocation,
                       sceneDataBuffer.allocationInfo.offset,
                       sceneDataBuffer.allocationInfo.size);

    // create a descriptor set that binds that buffer and update it
    const auto sceneDataDescriptorSet =
        this->frameDescriptors.at(this->get_current_frame())
            .allocate(this->_gpuSceneDataDescriptorLayout);

    {
        vkutils::DescriptorWriter writer;
        writer.write_buffer(0, sceneDataBuffer.buffer,
                            sizeof(this->_sceneDataUBO), 0,
                            VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER);
        writer.write_image(1,
                           this->_environmentMaps.at(this->_selectedHDRi)
                               .diffuseIrradiance.imageView,
                           VK_NULL_HANDLE,
                           VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                           VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE);
        writer.write_image(2, VK_NULL_HANDLE, this->_defaultSamplerLinear,
                           VK_IMAGE_LAYOUT_UNDEFINED,
                           VK_DESCRIPTOR_TYPE_SAMPLER);
        writer.write_image(3,
                           this->_environmentMaps.at(this->_selectedHDRi)
                               .specularRoughness.imageView,
                           VK_NULL_HANDLE,
                           VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                           VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE);
        writer.write_image(4, VK_NULL_HANDLE, this->_defaultSamplerLinear,
                           VK_IMAGE_LAYOUT_UNDEFINED,
                           VK_DESCRIPTOR_TYPE_SAMPLER);

        writer.write_image(5, this->_HDRSpecularBrdfLUT.imageView,
                           VK_NULL_HANDLE,
                           VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                           VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE);
        writer.write_image(6, VK_NULL_HANDLE, this->_defaultSamplerLinear,
                           VK_IMAGE_LAYOUT_UNDEFINED,
                           VK_DESCRIPTOR_TYPE_SAMPLER);

        writer.update_set(this->logicalDevice, sceneDataDescriptorSet);
    }

    /* -- Dynamically allocate descriptor set for binding texture -- */

    // allocate the set
    // const auto textureDescriptorSet =
    //     this->frameDescriptors.at(this->get_current_frame())
    //         .allocate(this->_singleImageDescriptorLayout);

    // write the descriptors
    // {
    //     vkutils::DescriptorWriter writer;
    //     writer.write_image(0, this->_errorTexture.imageView, VK_NULL_HANDLE,
    //                        VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
    //                        VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE);
    //     writer.write_image(1, VK_NULL_HANDLE, this->_defaultSamplerNearest,
    //                        VK_IMAGE_LAYOUT_UNDEFINED,
    //                        VK_DESCRIPTOR_TYPE_SAMPLER);
    //
    //     writer.update_set(this->logicalDevice, textureDescriptorSet);
    // }

    /* -- Mesh Draw -- */

    // bind pipeline and set dynamic state
    // vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
    //                   this->_meshPipeline);
    // vkCmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
    //                         this->_meshPipelineLayout, 0, 1,
    //                         &textureDescriptorSet, 0, nullptr);
    // vkCmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
    //                         this->_meshPipelineLayout, 0, 1,
    //                         &this->descriptorSets.at(this->get_current_frame()),
    //                         0, nullptr);

    {
        // draw all the surfaces provided by the scene graph
        auto drawSurface = [&](const sg::RenderObject obj) {
            std::array descSets = {
                sceneDataDescriptorSet,
                static_cast<VkDescriptorSet>(VK_NULL_HANDLE),
            };

            // TODO: Probably shouldn't re-bind data every draw...
            const auto [idxCount, firstIdx, idxBuffer, vtxBufferAddr, material,
                        transform] = obj;

            // choose to use pipeline with/without sample-rate shading
            const vkutils::MaterialPipeline* const matPipeline =
                this->sampleShadingEnabled ? material->matPipelineSampleShading
                                           : material->matPipeline;

            vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
                              matPipeline->pipeline);

            // bind both the global scene data and material-specific data
            descSets.at(1) = material->descriptorSet;
            vkCmdBindDescriptorSets(commandBuffer,
                                    VK_PIPELINE_BIND_POINT_GRAPHICS,
                                    matPipeline->layout, 0, descSets.size(),
                                    descSets.data(), 0, nullptr);

            vkCmdBindIndexBuffer(commandBuffer, idxBuffer, 0,
                                 VK_INDEX_TYPE_UINT32);

            // push constants provide surface-specific data
            const vkutils::GPUDrawPushConstants pushConstants = {
                .modelTransform = transform,
                .vertexBufferAddress = vtxBufferAddr,
                .albedo = this->_materialAlbedo,
                .roughness = this->_materialRoughness,
                .metallic = this->_materialMetallic,
                .occlusion = this->_materialOcclusion,
                .emissive = this->_materialEmissive,
                .normal = this->_materialNormal,
                .attenuaton = this->_lightAttenuation,
            };

            vkCmdPushConstants(commandBuffer, matPipeline->layout,
                               VK_SHADER_STAGE_VERTEX_BIT |
                                   VK_SHADER_STAGE_FRAGMENT_BIT,
                               0, sizeof(pushConstants), &pushConstants);

            vkCmdDrawIndexed(commandBuffer, idxCount, 1, firstIdx, 0, 0);

            // count triangles, draw calls
            ++this->_engineStats.drawcallCount;
            this->_engineStats.triangleCount += obj.idxCount / 3;
        };

        // draw all the opaque surfaces first to avoid depth buffer glitches
        for (auto& surface : this->_mainDrawList.opaqueSurfaces) {
            drawSurface(surface);
        }
        for (auto& surface : this->_mainDrawList.transparentSurfaces) {
            drawSurface(surface);
        }
    }

    // const auto push_constants = this->_update_push_constants();
    //
    // vkCmdPushConstants(commandBuffer, this->_meshPipelineLayout,
    //                    VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(push_constants),
    //                    &push_constants);
    // // still need IBO, even with vertex pulling D:
    // vkCmdBindIndexBuffer(commandBuffer,
    //                      this->_testMeshes.at(0)->buffers.indexBuffer.buffer,
    //                      0, VK_INDEX_TYPE_UINT32);
    //
    // vkCmdDrawIndexed(commandBuffer,
    //                  this->_testMeshes.at(0)->surfaces.at(0).count, 1,
    //                  this->_testMeshes.at(0)->surfaces.at(0).startIdx, 0, 0);

    /* -- Draw the skybox -- */
    const auto cubemapSet = this->frameDescriptors.at(this->get_current_frame())
                                .allocate(this->_singleCubemapLayout);

    { // TODO: This is hardcoded; you know what to do...
        vkutils::DescriptorWriter writer;
        writer.write_image(
            0,
            this->_environmentMaps.at(this->_selectedHDRi).radiance.imageView,
            VK_NULL_HANDLE, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
            VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE);
        writer.write_image(1, VK_NULL_HANDLE, this->_defaultSamplerLinear,
                           VK_IMAGE_LAYOUT_UNDEFINED,
                           VK_DESCRIPTOR_TYPE_SAMPLER);
        writer.update_set(this->logicalDevice, cubemapSet);
    }

    vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
                      this->_skyboxPipeline.pipeline);

    const std::array descSets = {
        sceneDataDescriptorSet,
        cubemapSet,
    };
    vkCmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
                            this->_skyboxPipeline.layout, 0, descSets.size(),
                            descSets.data(), 0, nullptr);

    const auto cube = this->_loadedObjects.at("assets/models/cube.obj");

    vkCmdPushConstants(commandBuffer, this->_skyboxPipeline.layout,
                       VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(VkDeviceAddress),
                       &cube.buffers.vertexBufferAddress);

    vkCmdBindIndexBuffer(commandBuffer, cube.buffers.indexBuffer.buffer, 0,
                         VK_INDEX_TYPE_UINT32);

    vkCmdDrawIndexed(commandBuffer, cube.surfaces.at(0).count, 1, 0, 0, 0);

    /* --------------------- */

    // stop the clock!
    const auto endTime = std::chrono::system_clock::now();

    const auto elapsedMicroS =
        std::chrono::duration_cast<std::chrono::microseconds>(endTime -
                                                              startTime);
    this->_engineStats.meshDrawTime = elapsedMicroS.count() / 1'000.0;
} // VulkanEngine::_draw_geometry

void VulkanEngine::_draw_grid(const VkCommandBuffer commandBuffer) const {
    // bind pipeline and set dynamic state
    vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS,
                      this->_gridPipeline);

    const auto push_constants = this->_grid_push_constants();

    vkCmdPushConstants(commandBuffer, this->_gridPipelineLayout,
                       VK_SHADER_STAGE_VERTEX_BIT |
                           VK_SHADER_STAGE_FRAGMENT_BIT,
                       0, sizeof(push_constants), &push_constants);
    vkCmdBindIndexBuffer(commandBuffer, this->_gridIndices.buffer, 0,
                         VK_INDEX_TYPE_UINT32);

    vkCmdDrawIndexed(commandBuffer, 6, 1, 0, 0, 0);
} // VulkanEngine::_draw_grid

auto VulkanEngine::_draw_skybox(const VkCommandBuffer cmdBuf) -> void const {

} // VulkanEngine::_draw_skybox

void VulkanEngine::drawFrame(void) {
    /* -- Wait until previous frame has finished -- */

    // fourth param: wait for *all* fences in array (VK_FALSE => wait for
    // *any*) fifth param: timeout
    vkWaitForFences(this->logicalDevice, 1,
                    &this->inFlightFences.at(this->get_current_frame()),
                    VK_TRUE, std::numeric_limits<uint64_t>::max());

    /* -- Acquire an image from the swap chain -- */

    uint32_t imageIndex = 0; // index into, e.g., this->swapChainImages
    VkResult res = vkAcquireNextImageKHR(
        this->logicalDevice, this->swapChain,
        std::numeric_limits<uint64_t>::max(),
        this->imageAvailableSemaphores.at(this->get_current_frame()),
        VK_NULL_HANDLE, &imageIndex);

    // check if swap chain still compatible with surface
    if (res == VK_ERROR_OUT_OF_DATE_KHR) {
        this->framebufferResized = true;
        return; // we'll try again next frame
    } else if (res != VK_SUCCESS && res != VK_SUBOPTIMAL_KHR) {
        // suboptimal still considered a "success" result
        throw std::runtime_error("failed to acquire swap chain image!");
    }

    // only reset the fence if we are submitting work
    vkResetFences(this->logicalDevice, 1,
                  &this->inFlightFences.at(this->get_current_frame()));

    /* -- Clear per-frame data, reset descriptor pools -- */

    this->perFrameObjects.at(this->get_current_frame()).flush();
    this->frameDescriptors.at(this->get_current_frame()).reset_pools();

    /* -- Record a command buffer which draws the scene onto that image -- */

    const auto commandBuffer =
        this->commandBuffers.at(this->get_current_frame());

    vkResetCommandBuffer(commandBuffer, 0);
    // this->recordCommandBuffer(cmdBuf, imageIndex);
    this->recordDynamicCommandBuffer(commandBuffer, imageIndex);

    /* -- Submit the recorded command buffer -- */

    // tell Vulkan to wait to write write colors to the image until it's
    // available (preceding stages could be executed while waiting)
    // Note: These arrays have a direct correspondence. We could wait at
    // multiple different stages on different semaphores.
    // const VkSemaphore waitSemaphores[] = {
    //    this->imageAvailableSemaphores.at(this->get_current_frame())};
    // const VkPipelineStageFlags waitStages[] = {
    //    /* note that we could also use VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT
    //    */ VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT};

    const auto waitInfo = vxn::vkutils::semaphore_submit_info(
        this->imageAvailableSemaphores.at(this->get_current_frame()),
        VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT);

    // const VkSemaphore signalSemaphores[] = {
    //     this->renderFinishedSemaphores.at(this->get_current_frame())};

    // we'll signal the other semaphore at the end of the graphics pipeline,
    // when rendering is finished
    const auto signalInfo = vxn::vkutils::semaphore_submit_info(
        this->renderFinishedSemaphores.at(this->get_current_frame()),
        VK_PIPELINE_STAGE_2_ALL_GRAPHICS_BIT);

    const auto commandInfo =
        vxn::vkutils::command_buffer_submit_info(commandBuffer);

    // update uniform buffer objects
    // this->updateUniformBuffer(this->get_current_frame());

    // VkSubmitInfo submitInfo{};
    // submitInfo = {
    //     .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO,

    //    // specify which semaphores to wait on before execution begins and
    //    in
    //    // which stage(s) of the pipeline to wait
    //    .waitSemaphoreCount = 1,
    //    .pWaitSemaphores = waitSemaphores,
    //    .pWaitDstStageMask = waitStages,

    //    // which command buffers to submit for execution
    //    .commandBufferCount = 1,
    //    .pCommandBuffers = &cmdBuf,

    //    // which semaphores to signal once command buffers finish
    //    execution .signalSemaphoreCount = 1, .pSignalSemaphores =
    //    signalSemaphores,
    //};

    const std::array<VkSemaphoreSubmitInfo, 1> waitInfos = {waitInfo};
    const std::array<VkCommandBufferSubmitInfo, 1> commandInfos = {commandInfo};
    const std::array<VkSemaphoreSubmitInfo, 1> signalInfos = {signalInfo};

    const auto submitInfo =
        vxn::vkutils::submit_info(waitInfos, commandInfos, signalInfos);

    // fence will be signaled when the command buffers finish execution
    // (i.e., when it's safe to re-use the buffers)
    if (vkQueueSubmit2(this->graphicsQueue, 1, &submitInfo,
                       this->inFlightFences.at(this->get_current_frame())) !=
        VK_SUCCESS) {
        throw std::runtime_error("failed to submit draw command buffer!");
    }

    /* -- Present the swap chain image -- */

    const std::vector<VkSwapchainKHR> swapChains = {this->swapChain};

    VkPresentInfoKHR presentInfo{};
    presentInfo = {
        .sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR,
        .pNext = VK_NULL_HANDLE,

        // wait for command buffers to finish executing
        .waitSemaphoreCount = 1,
        .pWaitSemaphores = &signalInfo.semaphore,

        // swap chains to present to, indices of image(s)
        .swapchainCount = static_cast<uint32_t>(swapChains.size()),
        .pSwapchains = swapChains.data(),
        .pImageIndices = &imageIndex,

        // not necessary when using a single swap chain, ofc
        .pResults = nullptr, // optional
    };

    // ~finally~ submit request to present an image to the swap chain
    res = vkQueuePresentKHR(this->presentQueue, &presentInfo);

    // recreate even on suboptimal, so we don't waste the next frame
    if (res == VK_ERROR_OUT_OF_DATE_KHR || res == VK_SUBOPTIMAL_KHR) {
        this->framebufferResized = true;
    } else if (res != VK_SUCCESS) {
        throw std::runtime_error("failed to present swap chain image!");
    }

    // advance to the next frame
    //++this->get_current_frame() %= MAX_FRAMES_IN_FLIGHT;
    ++this->frameCounter;
}

} // namespace vxn
