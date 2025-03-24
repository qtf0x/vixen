/**
 * @file LoadedGltf.cpp
 * @author Vincent Marias <qtf0x@pm.me>
 * @brief Part of the VixEn rendering engine.
 *
 * @desc
 * @copyright (c) 2025 Vincent Marias. All rights reserved.
 */

#include "LoadedGLTF.hpp"

#include "VulkanEngine.hpp"

namespace vxn {

auto LoadedGLTF::draw(const glm::mat4 topMtx, sg::DrawList& draws) -> void {
    // each root node will recursively call draw on its children
    for (const auto& node : this->_rootNodes) {
        node->draw(topMtx, draws);
    }
}

/* Getters ------------------------------------------------------------------ */

auto LoadedGLTF::getAllocator() -> vkutils::DescriptorAllocatorGrowable& {
    return this->_descriptorAllocator;
}

auto LoadedGLTF::getMaterialBuffer() const -> vkutils::AllocatedBuffer {
    return this->_materialDataBuffer;
}

auto LoadedGLTF::getSampler(const std::size_t& idx) const -> VkSampler {
    return this->_samplers.at(idx);
}

/* Setters ------------------------------------------------------------------ */

auto LoadedGLTF::setCreator(VulkanEngine* const engine) -> void {
    this->_creator = engine;
}

auto LoadedGLTF::setMaterialBuffer(const vkutils::AllocatedBuffer buffer)
    -> void {
    this->_materialDataBuffer = buffer;
}

auto LoadedGLTF::addSampler(VkSampler const sampler) -> void {
    this->_samplers.push_back(sampler);
}

auto LoadedGLTF::addMaterial(
    const std::string name,
    const std::shared_ptr<vkutils::MaterialInstance> material) -> void {
    if (material.get()) {
        this->_materials[name] = material;
    }
}

auto LoadedGLTF::addMesh(const std::string name,
                         const std::shared_ptr<vkutils::Mesh> mesh) -> void {
    if (mesh.get()) {
        this->_meshes[name] = mesh;
    }
}

auto LoadedGLTF::addNode(const std::string name,
                         const std::shared_ptr<sg::Node> node) -> void {
    if (node.get()) {
        this->_nodes[name] = node;
    }
}

auto LoadedGLTF::addRootNode(const std::shared_ptr<sg::Node> node) -> void {
    if (node.get()) {
        this->_rootNodes.push_back(node);
    }
}

} // namespace vxn
