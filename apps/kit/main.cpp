/**
 * @file main.cpp
 * @author Vincent Marias <qtf0x@pm.me>
 * @brief Part of the VixEn rendering engine.
 *
 * @desc
 * @copyright (c) 2025 Vincent Marias. All rights reserved.
 */

#include <vixen/vixen.hpp>

#include <print>

int main() {
    if (constexpr VkFormat fmt = VK_FORMAT_D32_SFLOAT_S8_UINT;
        vxn::has_stencil_component(fmt)) {
        std::print("Hello, world!\n");
    }
}
