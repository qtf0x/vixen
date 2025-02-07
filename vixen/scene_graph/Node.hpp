/**
 * @file Node.hpp
 * @author Vincent Marias <qtf0x@pm.me>
 * @brief Part of the VixEn rendering engine.
 *
 * @desc Renderable scene node. Owns children nodes and transformations to
 * propagate to them.
 * @copyright (c) 2025 Vincent Marias. All rights reserved.
 */

#pragma once

#include "IRenderable.hpp"
#include "types.hpp"

#include <memory> // for weak_ptr, shared_ptr
#include <vector>

namespace vxn::sg {

class Node : public IRenderable {
  public:
    void draw(glm::mat4 topMtx, DrawList& draws) override;

    void setModelTransform(glm::mat4 transform);
    auto setParent(const std::weak_ptr<Node>& parent) -> void;

    auto addChild(const std::shared_ptr<Node>& child) -> void;

    auto getParent() const -> std::weak_ptr<Node>;

  protected:
    std::weak_ptr<Node> _parent; // avoids dependency cycle
    std::vector<std::shared_ptr<Node>> _children;
    glm::mat4 _modelTransform = {};
};

} // namespace vxn::sg
