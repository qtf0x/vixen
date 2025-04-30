/**
 * @file types.hpp
 * @author Vincent Marias <qtf0x@pm.me>
 * @brief Part of the VixEn rendering engine.
 *
 * @desc
 * @copyright (c) 2025 Vincent Marias. All rights reserved.
 */

#pragma once

#include <stdfloat> // for float32_t

#include <cstdint> // for uint32_t

namespace vxn {

using f32 = std::float32_t;

using u32 = std::uint32_t;

/** Controls the type of projection transformation that is performed by the
 * camera. In particular, this determines the shape of the view frustum
 * before it gets transformed to clip space. */
enum class ProjectionType : uint8_t { NONE = 0u, PERSPECTIVE, ORTHOGRAPHIC };

} // namespace vxn
