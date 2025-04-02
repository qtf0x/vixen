/**
 * @file vectors.cpp
 * @author Vincent Marias <qtf0x@pm.me>
 * @brief Part of the VixEn rendering engine.
 *
 * @desc
 * @copyright (c) 2025 Vincent Marias. All rights reserved.
 */

#include "vectors.hpp"
#include "types.hpp" // for f32

#include <cmath>   // for sqrt
#include <cstddef> // for size_t

namespace vxn {

vec3::vec3(const f32 a, const f32 b, const f32 c) : x{a}, y{b}, z{c} {};

/* Accessors ---------------------------------------------------------------- */

f32& vec3::operator[](const std::size_t idx) { return (&x)[idx < 3 ? idx : 0]; }

const f32& vec3::operator[](const std::size_t idx) const {
    return (&x)[idx < 3 ? idx : 0];
}

/* Scalar operations -------------------------------------------------------- */

vec3& vec3::operator*=(const f32 scalar) {
    x *= scalar;
    y *= scalar;
    z *= scalar;

    return *this;
}

vec3& vec3::operator/=(const f32 scalar) { return (*this *= 1.f32 / scalar); }

inline vec3 operator*(const vec3& vector, const f32 scalar) {
    return {
        vector.x * scalar,
        vector.y * scalar,
        vector.z * scalar,
    };
}

inline vec3 operator*(const f32 scalar, const vec3& vector) {
    return {
        vector.x * scalar,
        vector.y * scalar,
        vector.z * scalar,
    };
}

inline vec3 operator/(const vec3& vector, const f32 scalar) {
    return vector * (1.f32 / scalar);
}

inline vec3 operator-(const vec3& vector) { return vector * -1.f32; }

/* Magnitude ---------------------------------------------------------------- */

inline f32 magnitude(const vec3& vector) {
    return std::sqrt(vector.x * vector.x + vector.y * vector.y +
                     vector.z * vector.z);
}

inline vec3 nrm(const vec3& vector) { return vector / magnitude(vector); }

/* Vector addition ---------------------------------------------------------- */

vec3& vec3::operator+=(const vec3& vector) {
    x += vector.x;
    y += vector.y;
    z += vector.z;

    return *this;
}

vec3& vec3::operator-=(const vec3& vector) {
    x -= vector.x;
    y -= vector.y;
    z -= vector.z;

    return *this;
}

inline vec3 operator+(const vec3& lhs, const vec3& rhs) {
    return {
        lhs.x + rhs.x,
        lhs.y + rhs.y,
        lhs.z + rhs.z,
    };
}

inline vec3 operator-(const vec3& lhs, const vec3& rhs) {
    return {
        lhs.x - rhs.x,
        lhs.y - rhs.y,
        lhs.z - rhs.z,
    };
}

} // namespace vxn
