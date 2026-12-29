#pragma once

#include <cmath>

namespace motor
{
class Vec3
{
public:
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;

    constexpr Vec3() = default;
    constexpr Vec3(float x_, float y_, float z_) : x(x_), y(y_), z(z_) {}

    constexpr bool operator==(const Vec3& rhs) const
    {
        return x == rhs.x && y == rhs.y && z == rhs.z;
    }
    constexpr bool operator!=(const Vec3& rhs) const { return !(*this == rhs); }

    constexpr Vec3 operator+(const Vec3& rhs) const
    {
        return {x + rhs.x, y + rhs.y, z + rhs.z};
    }
    constexpr Vec3 operator-(const Vec3& rhs) const
    {
        return {x - rhs.x, y - rhs.y, z - rhs.z};
    }
    constexpr Vec3 operator*(const Vec3& rhs) const
    {
        return {x * rhs.x, y * rhs.y, z * rhs.z};
    }
    constexpr Vec3 operator*(float value) const
    {
        return {x * value, y * value, z * value};
    }
    constexpr Vec3 operator/(float value) const
    {
        return {x / value, y / value, z / value};
    }
    constexpr Vec3 operator/(const Vec3& rhs) const
    {
        return {x / rhs.x, y / rhs.y, z / rhs.z};
    }

    constexpr Vec3& operator+=(const Vec3& rhs)
    {
        x += rhs.x;
        y += rhs.y;
        z += rhs.z;
        return *this;
    }
    constexpr Vec3& operator-=(const Vec3& rhs)
    {
        x -= rhs.x;
        y -= rhs.y;
        z -= rhs.z;
        return *this;
    }
    constexpr Vec3& operator*=(float value)
    {
        x *= value;
        y *= value;
        z *= value;
        return *this;
    }
    constexpr Vec3& operator/=(float value)
    {
        x /= value;
        y /= value;
        z /= value;
        return *this;
    }

    float length() const { return std::hypot(x, y, z); }
    Vec3 norm() const
    {
        const float magnitude = length();
        return magnitude == 0.0f ? Vec3{} : *this / magnitude;
    }
    Vec3 norm(float magnitude) const
    {
        const float currentLength = length();
        return currentLength == 0.0f ? Vec3{} : *this * (magnitude / currentLength);
    }
    constexpr float dot(const Vec3& rhs) const
    {
        return x * rhs.x + y * rhs.y + z * rhs.z;
    }
    constexpr Vec3 cross(const Vec3& rhs) const
    {
        return {y * rhs.z - z * rhs.y,
                z * rhs.x - x * rhs.z,
                x * rhs.y - y * rhs.x};
    }
};

constexpr Vec3 operator*(float value, const Vec3& vector)
{
    return vector * value;
}
} // namespace motor
