/**
 * @file types.hpp
 * @author Vincent Marias <qtf0x@pm.me>
 * @brief Part of the VixEn rendering engine.
 *
 * @desc 
 * @copyright (c) 2025 Vincent Marias. All rights reserved.
 */

#pragma once

#include "../vk_types.hpp"

namespace vxn::sg {

struct RenderObject {
    uint32_t idxCount = 0;
    uint32_t firstIdx = 0;
    VkBuffer idxBuffer = VK_NULL_HANDLE;
    VkDeviceAddress vtxBufferAddr = 0x0;

    vkutils::MaterialInstance* material = nullptr;
    glm::mat4 transform = {};
};

struct DrawList {
    std::vector<RenderObject> opaqueSurfaces;
    std::vector<RenderObject> transparentSurfaces;
};

}
