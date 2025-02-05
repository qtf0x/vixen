/**
 * @file Node.cpp
 * @author Vincent Marias <qtf0x@pm.me>
 * @brief Part of the VixEn rendering engine.
 *
 * @desc
 * @copyright (c) 2025 Vincent Marias. All rights reserved.
 */

#include "Node.hpp"

namespace vxn::sg {

void Node::draw(const glm::mat4 topMtx, DrawList& draws) {
    // propagate our transform to children
    const auto composedTransform = topMtx * this->_modelTransform;

    for (const auto& child : this->_children) {
        child->draw(composedTransform, draws);
    }
}

void Node::set_model_transform(const glm::mat4 transform) {
    this->_modelTransform = transform;
}

} // namespace vxn::sg
