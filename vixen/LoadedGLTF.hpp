/**
 * @file LoadedGltf.hpp
 * @author Vincent Marias <qtf0x@pm.me>
 * @brief Part of the VixEn rendering engine.
 *
 * @desc
 * @copyright (c) 2025 Vincent Marias. All rights reserved.
 */

#pragma once

#include "scene_graph/IRenderable.hpp"
#include "scene_graph/Node.hpp"
#include "scene_graph/types.hpp"

#include "DescriptorAllocatorGrowable.hpp"
#include "vk_types.hpp"

#include <memory> // for shared_ptr
#include <string>
#include <unordered_map>
#include <vector>

namespace vxn {

class VulkanEngine; // forward declaration

class LoadedGLTF : sg::IRenderable {
  public:
    auto draw(glm::mat4 topMtx, sg::DrawList& draws) -> void override;

    /* Getters -------------------------------------------------------------- */

    auto getAllocator() -> vkutils::DescriptorAllocatorGrowable&;
    auto getMaterialBuffer() const -> vkutils::AllocatedBuffer;
    auto getSampler(const std::size_t& idx) const -> VkSampler;

    /* Setters -------------------------------------------------------------- */

    auto setCreator(VulkanEngine* engine) -> void;
    auto setMaterialBuffer(vkutils::AllocatedBuffer buffer) -> void;

    auto addSampler(VkSampler sampler) -> void;
    auto addMaterial(std::string name,
                     std::shared_ptr<vkutils::MaterialInstance> material)
        -> void;
    auto addMesh(std::string name, std::shared_ptr<vkutils::Mesh> mesh) -> void;
    auto addNode(std::string name, std::shared_ptr<sg::Node> node) -> void;

    auto addRootNode(std::shared_ptr<sg::Node> node) -> void;

  private:
    // storage for all the data referenced by a glTF file
    std::unordered_map<std::string, std::shared_ptr<vkutils::Mesh>> _meshes;
    std::unordered_map<std::string, std::shared_ptr<sg::Node>> _nodes;
    std::unordered_map<std::string, vkutils::AllocatedImage> _textures;
    std::unordered_map<std::string, std::shared_ptr<vkutils::MaterialInstance>>
        _materials;

    // nodes that don't have a parent, for iterating through file in tree order
    std::vector<std::shared_ptr<sg::Node>> _rootNodes;

    std::vector<VkSampler> _samplers;

    vkutils::DescriptorAllocatorGrowable _descriptorAllocator = {};

    // one big buffer for every material in the file
    vkutils::AllocatedBuffer _materialDataBuffer = {};

    VulkanEngine* _creator = nullptr;
};

} // namespace vxn
