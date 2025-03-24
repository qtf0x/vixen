/**
 * @file MeshNode.hpp
 * @author Vincent Marias <qtf0x@pm.me>
 * @brief Part of the VixEn rendering engine.
 *
 * @desc
 * @copyright (c) 2025 Vincent Marias. All rights reserved.
 */

#pragma once

#include "Node.hpp"

#include "../vk_types.hpp"

#include <memory> // for shared_ptr

namespace vxn::sg {

class MeshNode : public Node {
public:
    void draw(glm::mat4 topMtx, DrawList& draws) override;

    void set_mesh(std::shared_ptr<vkutils::Mesh> mesh);
    std::shared_ptr<vkutils::Mesh> get_mesh();

private:
    std::shared_ptr<vkutils::Mesh> _mesh;
};

} // namespace vxn::sg
