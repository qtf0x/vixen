/**
 * @file SceneGraph.hpp
 * @author Vincent Marias <qtf0x@pm.me>
 * @brief Part of the VixEn rendering engine.
 *
 * @desc 
 * @copyright (c) 2025 Vincent Marias. All rights reserved.
 */

#pragma once

#include "Node.hpp"
#include "types.hpp"

namespace vxn::sg {

class SceneGraph {
public:

private:
    DrawList _drawList = {};
    Node* _rootNode = nullptr;
};

} // vxn
