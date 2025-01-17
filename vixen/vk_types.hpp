#pragma once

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

// #include <fmt/core.h>

#define GLM_FORCE_RADIANS
#define GLM_FORCE_DEFAULT_ALIGNED_GENTYPES
#define GLM_FORCE_DEPTH_ZERO_TO_ONE
#include <glm/mat4x4.hpp>
#include <glm/vec4.hpp>

#define VK_CHECK(call, name)                                                   \
    do {                                                                       \
        const auto res = call;                                                 \
        if (res != VK_SUCCESS) {                                               \
            throw std::runtime_error(                                          \
                std::format("Vulkan driver call {} failed [{}]", name,         \
                            string_VkResult(res)));                            \
        }                                                                      \
    } while (0);

namespace vxn::vkutils {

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
    std::optional<uint32_t> graphicsFamily;
    // it's possible the familes that support drawing and presentation are
    // different
    std::optional<uint32_t> presentFamily;
    std::optional<uint32_t> transferFamily;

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
};

struct AllocatedBuffer {
    VkBuffer buffer = VK_NULL_HANDLE;
    VmaAllocation allocation = nullptr;
    VmaAllocationInfo allocationInfo = {};

    VkDeviceAddress get_device_address(const VkDevice device) {
        const VkBufferDeviceAddressInfo addrInfo = {
            .sType = VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO,
            .buffer = this->buffer,
        };

        return vkGetBufferDeviceAddress(device, &addrInfo);
    }
};

struct Vertex {
    // split tex coords to pack fields
    glm::vec3 pos;
    float uv_x;
    glm::vec3 normal;
    float uv_y;
    glm::vec4 color;

    // see hash function below
    bool operator==(const Vertex& that) const {
        return this->pos == that.pos && this->uv_x == that.uv_x &&
               this->normal == that.normal && this->uv_y == that.uv_y &&
               this->color == that.color;
    }
};

// TODO: Hash function for Vertex buffer optimization
// namespace std {
// template <>
// struct hash<Vertex> {
//     size_t operator()(Vertex const& vertex) const {
//         return ((hash<glm::vec3>()(vertex.pos) ^
//                  (hash<glm::vec3>()(vertex.color) << 1)) >>
//                 1) ^
//                (hash<glm::vec2>()(vertex.texCoord) << 1);
//     }
// };
//} // namespace std

/** Holds the resources needed for a single mesh. */
struct GPUMeshBuffers {
    AllocatedBuffer indexBuffer{};
    AllocatedBuffer vertexBuffer{};
    VkDeviceAddress vertexBufferAddress = 0;
};

/** Push constants for mesh object draws. */
struct GPUDrawPushConstants {
    alignas(16) glm::mat4 worldMatrix{};
    alignas(8) VkDeviceAddress vertexBufferAddress = 0;
};

} // namespace vxn::vkutils
