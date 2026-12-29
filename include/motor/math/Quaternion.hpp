#pragma once

#include <motor/math/Vec3.hpp>

#include <cmath>

namespace motor
{
// Unit rotations use XYZW component order and right-hand composition.
class Quaternion
{
public:
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float w = 1.0f;

    constexpr Quaternion() = default;
    constexpr Quaternion(float x_, float y_, float z_, float w_)
        : x(x_), y(y_), z(z_), w(w_) {}

    static Quaternion fromAxisAngleDegrees(const Vec3& axis, float degrees)
    {
        const Vec3 unitAxis = axis.norm();
        if (unitAxis.length() == 0.0f)
        {
            return {};
        }
        constexpr float degreesToRadians = 0.01745329251994329577f;
        const float halfAngle = degrees * degreesToRadians * 0.5f;
        const float sine = std::sin(halfAngle);
        return {unitAxis.x * sine, unitAxis.y * sine, unitAxis.z * sine,
                std::cos(halfAngle)};
    }

    float length() const { return std::sqrt(x * x + y * y + z * z + w * w); }

    Quaternion normalized() const
    {
        const float magnitude = length();
        return magnitude == 0.0f
                   ? Quaternion{}
                   : Quaternion{x / magnitude, y / magnitude, z / magnitude,
                                w / magnitude};
    }

    Quaternion inverse() const
    {
        const float magnitudeSquared = x * x + y * y + z * z + w * w;
        return magnitudeSquared == 0.0f
                   ? Quaternion{}
                   : Quaternion{-x / magnitudeSquared, -y / magnitudeSquared,
                                -z / magnitudeSquared, w / magnitudeSquared};
    }

    constexpr Quaternion operator*(const Quaternion& rhs) const
    {
        return {w * rhs.x + x * rhs.w + y * rhs.z - z * rhs.y,
                w * rhs.y - x * rhs.z + y * rhs.w + z * rhs.x,
                w * rhs.z + x * rhs.y - y * rhs.x + z * rhs.w,
                w * rhs.w - x * rhs.x - y * rhs.y - z * rhs.z};
    }

    Vec3 rotate(const Vec3& direction) const
    {
        const Quaternion unit = normalized();
        const Quaternion vector{direction.x, direction.y, direction.z, 0.0f};
        const Quaternion result = unit * vector * unit.inverse();
        return {result.x, result.y, result.z};
    }
};
} // namespace motor
