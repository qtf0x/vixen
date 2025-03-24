/**
 * @file vectors.hpp
 * @author Vincent Marias <qtf0x@pm.me>
 * @brief Part of the VixEn rendering engine.
 *
 * @desc
 * @copyright (c) 2025 Vincent Marias. All rights reserved.
 */

#pragma once

#include "types.hpp" // for f32

#include <cstddef> // for size_t

namespace vxn {

class vec3 {
  public:
    vec3() = default;
    vec3(f32 a, f32 b, f32 c);

    /* Members -------------------------------------------------------------- */

    union {
        f32 x, r, u = {};
    };
    union {
        f32 y, g, v = {};
    };
    union {
        f32 z, b, w = {};
    };

    /* Accessors ------------------------------------------------------------ */

    f32& operator[](std::size_t idx);
    const f32& operator[](std::size_t idx) const;

    /* Scalar operations ---------------------------------------------------- */

    vec3& operator*=(f32 scalar);
    vec3& operator/=(f32 scalar);

    /* Vector addition ------------------------------------------------------ */

    vec3& operator+=(const vec3& vector);
    vec3& operator-=(const vec3& vector);
};

/* Scalar operations -------------------------------------------------------- */

inline vec3 operator*(const vec3& vector, f32 scalar);
inline vec3 operator*(f32 scalar, const vec3& vector);

inline vec3 operator/(const vec3& vector, f32 scalar);
inline vec3 operator-(const vec3& vector);

/* Magnitude ---------------------------------------------------------------- */

inline f32 magnitude(const vec3& vector);

inline vec3 nrm(const vec3& vector);

/* Vector addition ---------------------------------------------------------- */

inline vec3 operator+(const vec3& lhs, const vec3& rhs);
inline vec3 operator-(const vec3& lhs, const vec3& rhs);

} // namespace vxn
