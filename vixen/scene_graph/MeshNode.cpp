/**
 * @file MeshNode.cpp
 * @author Vincent Marias <qtf0x@pm.me>
 * @brief Part of the VixEn rendering engine.
 *
 * @desc
 * @copyright (c) 2025 Vincent Marias. All rights reserved.
 */

#include "MeshNode.hpp"

namespace vxn::sg {

void MeshNode::draw(const glm::mat4 topMtx, DrawList& draws) {
    // do our work
    const auto composedTransform = topMtx * this->_modelTransform;

    // each surface in the mesh represented by a single RenderObject
    for (const auto& surface : this->_mesh->surfaces) {
        RenderObject obj = {
            .idxCount = surface.count,
            .firstIdx = surface.startIdx,
            .idxBuffer = this->_mesh->buffers.indexBuffer.buffer,
            .vtxBufferAddr = this->_mesh->buffers.vertexBufferAddress,

            .material = surface.material.get(),
            .transform = composedTransform,
        };

        if (obj.material->passType == vkutils::MaterialPass::OPAQUE) {
            draws.opaqueSurfaces.push_back(obj);
        } else if (obj.material->passType ==
                   vkutils::MaterialPass::TRANSPARENT) {
            draws.transparentSurfaces.push_back(obj);
        }
    }

    // call parent override
    this->Node::draw(topMtx, draws);
}

void MeshNode::set_mesh(const std::shared_ptr<vkutils::Mesh> mesh) {
    this->_mesh = mesh;
}

std::shared_ptr<vkutils::Mesh> MeshNode::get_mesh() { return this->_mesh; }

} // namespace vxn::sg
