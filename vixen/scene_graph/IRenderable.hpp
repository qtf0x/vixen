/**
 * @file IRenderable.hpp
 * @author Vincent Marias <qtf0x@pm.me>
 * @brief Part of the VixEn rendering engine.
 *
 * @desc Interface for a renderable node in the scene graph.
 * @copyright (c) 2025 Vincent Marias. All rights reserved.
 */

#pragma once

#include "../vk_types.hpp"
#include "types.hpp"

namespace vxn::sg {

class IRenderable {
  public:
    virtual ~IRenderable() = default;

    virtual void draw(glm::mat4 topMtx, DrawList& draws) = 0;
};

} // namespace vxn::sg
