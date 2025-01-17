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
    // split tex coords to pack fields
    glm::vec3 pos;
    float uv_x;
    glm::vec3 normal;
    float uv_y;
    glm::vec4 color;

    bool operator==(const Vertex& that) const {
        return this->pos == that.pos && this->uv_x == that.uv_x &&
               this->normal == that.normal && this->uv_y == that.uv_y &&
               this->color == that.color;
    }
};

// TODO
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
