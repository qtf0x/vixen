#pragma once

#include "types.hpp"

#include <array>
#include <deque>
#include <format>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

#include <cstdint> // for uint32_t

#define VK_USE_PLATFORM_WAYLAND_KHR
#define GLFW_INCLUDE_NONE
#define GLFW_INCLUDE_VULKAN // GLFW will include vulkan.h itself
#include <GLFW/glfw3.h>

#include <vk_mem_alloc.h>
#include <vulkan/vk_enum_string_helper.h>

#define GLM_FORCE_RADIANS
#define GLM_FORCE_DEFAULT_ALIGNED_GENTYPES
#define GLM_FORCE_DEPTH_ZERO_TO_ONE
#include <glm/mat4x4.hpp>
#include <glm/vec4.hpp>
#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/hash.hpp>
#include <glm/gtx/quaternion.hpp>

#define VK_CHECK(call)                                                         \
    do {                                                                       \
        const auto res = call;                                                 \
        if (res != VK_SUCCESS) {                                               \
            throw std::runtime_error(                                          \
                std::format("Vulkan driver call {} failed [{}]", #call,        \
                            string_VkResult(res)));                            \
        }                                                                      \
    } while (0);

namespace vxn::vkutils {

struct EngineStats {
    float frameTime = 0.f;
    uint32_t triangleCount = 0;
    uint32_t drawcallCount = 0;
    float sceneUpdateTime = 0.f;
    float meshDrawTime = 0.f;
};

/**
 * Holds data structures that are duplicated per frame in flight.
 */
// struct FrameData {
//     VkBuffer uniformBuffer = VK_NULL_HANDLE;
//     VkDeviceMemory uniformBufferMemory = VK_NULL_HANDLE;
//     void* uniformBufferMapped = nullptr;

//    VkDescriptorSet descriptorSet = VK_NULL_HANDLE;

//    VkCommandPool graphicsCommandPool = VK_NULL_HANDLE;
//    VkCommandBuffer graphicsCommandBuffer = VK_NULL_HANDLE;

//    VkSemaphore imageAvailableSemaphore = VK_NULL_HANDLE;
//    VkSemaphore renderFinishedSemaphore = VK_NULL_HANDLE;
//    VkFence inFlightFence = VK_NULL_HANDLE;
//};

// std::array<FrameData, MAX_FRAMES_IN_FLIGHT> frames;

/**
 * Stores indices for each of the available queue families, if any.
 */
struct QueueFamilyIndices {
    // 0 is obviously a valid queue family index, no guarantees on upper
    // bound
    // => just use optional
    std::optional<uint32_t> graphicsFamily = {};
    // it's possible the familes that support drawing and presentation are
    // different
    std::optional<uint32_t> presentFamily = {};
    std::optional<uint32_t> transferFamily = {};

    /**
     * It's likely these will be the same, but we'll treat them as if they
     * could be different.
     */
    bool isComplete(void) const {
        return this->graphicsFamily.has_value() &&
               this->presentFamily.has_value() &&
               this->transferFamily.has_value();
    }
};

enum class CommandType : uint32_t { GRAPHICS_CMD, TRANSFER_CMD, PRESENT_CMD };

/**
 * Stores information about surface properties for purposes of determining
 * swap chain support.
 */
struct SwapChainSupportDetails {
    // basic surface capabilities (min/max number of images in swap chian,
    // min/max width and height of images)
    VkSurfaceCapabilitiesKHR capabilities;
    // surface formats (pixel format, color space)
    std::vector<VkSurfaceFormatKHR> formats;
    // available presentation modes
    std::vector<VkPresentModeKHR> presentModes;
};

/**
 * Stores an image, along with its allocated memory and image view. Also has
 * members for metadata like extent and format.
 */
struct AllocatedImage {
    VkImage image = VK_NULL_HANDLE;
    VkImageView imageView = VK_NULL_HANDLE;
    VmaAllocation allocation = nullptr;

    VkExtent3D extent{};
    VkFormat format = VK_FORMAT_UNDEFINED;
    VkSampleCountFlags samples = VK_SAMPLE_COUNT_1_BIT;
    uint32_t mipLevels = 1;
};

struct AllocatedBuffer {
    VkBuffer buffer = VK_NULL_HANDLE;
    VmaAllocation allocation = nullptr;
    VmaAllocationInfo allocationInfo = {};

    VkDeviceAddress get_device_address(VkDevice const device) const {
        const VkBufferDeviceAddressInfo addrInfo = {
            .sType = VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO,
            .buffer = this->buffer,
        };

        return vkGetBufferDeviceAddress(device, &addrInfo);
    }
};

struct Vertex {
    // split tex coords to pack fields
    glm::vec3 pos = glm::vec3(0.f);
    float uv_x = 0.f;
    glm::vec3 normal = {0, -1.f, 0.f}; // "up" in Vulkan NDC
    float uv_y = 0.f;
    glm::vec4 color = glm::vec4(1.f);
    glm::vec4 tangent = {1.f, 0.f, 0.f, 1.f}; // "right"

    // see hash function below
    bool operator==(const Vertex& that) const = default;
};

/** Holds the resources needed for a single mesh. */
struct GPUMeshBuffers {
    AllocatedBuffer indexBuffer{};
    AllocatedBuffer vertexBuffer{};
    VkDeviceAddress vertexBufferAddress = 0;
};

/** Push constants for mesh object draws. */
struct GPUDrawPushConstants {
    alignas(16) glm::mat4 modelTransform{};
    // assuming same alignment as mat4/vec4
    alignas(16) VkDeviceAddress vertexBufferAddress = 0;
    alignas(4) VkBool32 albedo;
    alignas(4) VkBool32 roughness;
    alignas(4) VkBool32 metallic;
    alignas(4) VkBool32 occlusion;
    alignas(4) VkBool32 emissive;
    alignas(4) VkBool32 normal;
    alignas(4) VkBool32 attenuaton;
};

/** Push constants for drawing the infinite grid. */
struct GridPushConstants {
    alignas(16) glm::mat4 viewMtx = {};
    alignas(16) glm::mat4 projMtx = {};
    alignas(4) float nearPlane = 0.f;
    alignas(4) float farPlane = 0.f;
};

/** Uniform buffer of scene data. */
struct GPUSceneData {
    alignas(16) glm::mat4 view;
    alignas(16) glm::mat4 proj;
    alignas(16) glm::mat4 viewProj;

    alignas(16) glm::vec4 camPos;

    alignas(16) glm::vec4 lightPositions[4];
    alignas(16) glm::vec4 lightColors[4];

    // alignas(16) glm::vec4 ambientColor;
    // alignas(16) glm::vec4 sunlightDirection; // w for sun power
    // alignas(16) glm::vec4 sunlightColor;
};

struct Pipeline {
    VkPipeline pipeline = VK_NULL_HANDLE;
    VkPipelineLayout layout = VK_NULL_HANDLE;
};

struct EnvironmentMapHDR {
    AllocatedImage radiance = {};
    AllocatedImage diffuseIrradiance = {};
    AllocatedImage specularRoughness = {};
};

/* Materials ---------------------------------------------------------------- */

enum class MaterialPass : uint8_t { OPAQUE, TRANSPARENT, OTHER };

struct MaterialPipeline {
    VkPipeline pipeline = VK_NULL_HANDLE;
    VkPipelineLayout layout = VK_NULL_HANDLE;
};

struct MaterialInstance {
    MaterialPipeline* matPipeline = nullptr;
    MaterialPipeline* matPipelineSampleShading = nullptr;
    VkDescriptorSet descriptorSet = VK_NULL_HANDLE;
    MaterialPass passType = MaterialPass::OTHER;
};

/* Meshes ------------------------------------------------------------------- */

/** View into index buffer for a single surface/sub-mesh. */
struct Surface {
    uint32_t startIdx = 0;
    uint32_t count = 0;

    std::shared_ptr<MaterialInstance> material;
};

/** A single mesh, possibly with multiple surfaces. */
struct Mesh {
    std::string name; // loaded from scene description file

    std::vector<Surface> surfaces; // list of sub-meshes in the buffers
    GPUMeshBuffers buffers;        // index/vertex buffers
};

} // namespace vxn::vkutils

// TODO: Hash function for Vertex buffer optimization
template <>
struct std::hash<vxn::vkutils::Vertex> {
    std::size_t operator()(const vxn::vkutils::Vertex& vtx) const {
        std::size_t h1 = std::hash<glm::vec3>{}(vtx.pos);
        std::size_t h2 = std::hash<glm::vec4>{}(vtx.color);
        return h1 ^ (h2 << 1);
    }
};
