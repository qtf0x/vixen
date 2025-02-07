/**
 * @file Node.cpp
 * @author Vincent Marias <qtf0x@pm.me>
 * @brief Part of the VixEn rendering engine.
 *
 * @desc
 * @copyright (c) 2025 Vincent Marias. All rights reserved.
 */

#include "Node.hpp"

#include <cstring>

namespace vxn::sg {

void Node::draw(const glm::mat4 topMtx, DrawList& draws) {
    // propagate our transform to children
    const auto composedTransform = topMtx * this->_modelTransform;

    for (const auto& child : this->_children) {
        child->draw(composedTransform, draws);
    }
}

void Node::setModelTransform(const glm::mat4 transform) {
    this->_modelTransform = transform;
}

auto Node::setParent(const std::weak_ptr<Node>& parent) -> void {
    this->_parent = parent;
}

auto Node::addChild(const std::shared_ptr<Node>& child) -> void {
    this->_children.push_back(child);
}

auto Node::getParent() const -> std::weak_ptr<Node> {
    return this->_parent;
}

} // namespace vxn::sg
