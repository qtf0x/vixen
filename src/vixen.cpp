/**
 * @file vixen.cpp
 * @author Vincent Marias <qtf0x@pm.me>
 * @brief Part of the ViXEn render system.
 *
 * @desc Engine main public interface.
 * @copyright (c) 2025 Vincent Marias. All rights reserved.
 */

#include <vixen/vixen.hpp>

namespace vxn {

bool has_stencil_component(const VkFormat fmt) {
    return fmt == VK_FORMAT_D32_SFLOAT_S8_UINT || VK_FORMAT_D24_UNORM_S8_UINT;
}

} // namespace vxn
