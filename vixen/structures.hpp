#pragma once

#define GLFW_INCLUDE_VULKAN // GLFW will include vulkan.h itself
#include <GLFW/glfw3.h>

#define GLM_FORCE_RADIANS
// forces correct alignment requirements for most cases
#define GLM_FORCE_DEFAULT_ALIGNED_GENTYPES
// will use OpenGL range -1 to 1 otherwise
#define GLM_FORCE_DEPTH_ZERO_TO_ONE
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/hash.hpp>

#include <array>
#include <functional> // for hash

struct Vertex {
    glm::vec3 pos;
    glm::vec3 color;
    glm::vec2 texCoord;

    // describes at what rate to load data from memory throughout vertices
    static VkVertexInputBindingDescription getBindingDescription(void) {
        return {
            // using AoS
            .binding = 0,
            .stride = sizeof(Vertex),

            // move to the next data entry after each vertex
            .inputRate = VK_VERTEX_INPUT_RATE_VERTEX,
        };
    }

    // describes how to extract attributes from bindings
    static std::array<VkVertexInputAttributeDescription, 3>
    getAttributeDescriptions(void) {
        return {
            VkVertexInputAttributeDescription{
                // corresponds to location directive in shader
                .location = 0,
                .binding = 0,

                // uses color channels for all input types
                .format = VK_FORMAT_R32G32B32_SFLOAT,
                .offset = offsetof(Vertex, pos),
            },

            VkVertexInputAttributeDescription{
                .location = 1,
                .binding = 0,
                .format = VK_FORMAT_R32G32B32_SFLOAT,
                .offset = offsetof(Vertex, color),
            },

            VkVertexInputAttributeDescription{
                .location = 2,
                .binding = 0,
                .format = VK_FORMAT_R32G32_SFLOAT,
                .offset = offsetof(Vertex, texCoord),
            },
        };
    }

    bool operator==(const Vertex& that) const {
        return this->pos == that.pos && this->color == that.color &&
               this->texCoord == that.texCoord;
    }
};

namespace std {
template <>
struct hash<Vertex> {
    size_t operator()(Vertex const& vertex) const {
        return ((hash<glm::vec3>()(vertex.pos) ^
                 (hash<glm::vec3>()(vertex.color) << 1)) >>
                1) ^
               (hash<glm::vec2>()(vertex.texCoord) << 1);
    }
};
} // namespace std

struct Particle {
    glm::vec2 position;
    glm::vec2 velocity;
    glm::vec4 color;

    static VkVertexInputBindingDescription getBindingDescription(void) {
        return {
            .binding = 0,
            .stride = sizeof(Particle),

            .inputRate = VK_VERTEX_INPUT_RATE_VERTEX,
        };
    }

    static std::array<VkVertexInputAttributeDescription, 2>
    getAttributeDescriptions(void) {
        return {
            VkVertexInputAttributeDescription{
                .location = 0,
                .binding = 0,

                .format = VK_FORMAT_R32G32_SFLOAT,
                .offset = offsetof(Particle, position),
            },

            // don't need velocity in vertex shader (only used by compute
            // shader)

            VkVertexInputAttributeDescription{
                .location = 1,
                .binding = 0,
                .format = VK_FORMAT_R32G32B32A32_SFLOAT,
                .offset = offsetof(Particle, color),
            },
        };
    }
};
