#pragma once

#include <motor/math/Vec3.hpp>
#include <motor/math/Quaternion.hpp>

#include <array>
#include <cstddef>

namespace motor
{
class Mat4
{
public:
    // Column-major storage; access is expressed as (row, column).
    std::array<float, 16> elements{};

    constexpr Mat4() : elements{1.0f, 0.0f, 0.0f, 0.0f,
                                0.0f, 1.0f, 0.0f, 0.0f,
                                0.0f, 0.0f, 1.0f, 0.0f,
                                0.0f, 0.0f, 0.0f, 1.0f}
    {
    }

    static constexpr Mat4 identity() { return {}; }

    static constexpr Mat4 translation(const Vec3& offset)
    {
        Mat4 result;
        result(0, 3) = offset.x;
        result(1, 3) = offset.y;
        result(2, 3) = offset.z;
        return result;
    }

    static constexpr Mat4 scale(const Vec3& factors)
    {
        Mat4 result;
        result(0, 0) = factors.x;
        result(1, 1) = factors.y;
        result(2, 2) = factors.z;
        return result;
    }

    static Mat4 rotation(const Quaternion& orientation)
    {
        const Quaternion q = orientation.normalized();
        const float xx = q.x * q.x;
        const float yy = q.y * q.y;
        const float zz = q.z * q.z;
        const float xy = q.x * q.y;
        const float xz = q.x * q.z;
        const float yz = q.y * q.z;
        const float wx = q.w * q.x;
        const float wy = q.w * q.y;
        const float wz = q.w * q.z;

        Mat4 result;
        result(0, 0) = 1.0f - 2.0f * (yy + zz);
        result(0, 1) = 2.0f * (xy - wz);
        result(0, 2) = 2.0f * (xz + wy);
        result(1, 0) = 2.0f * (xy + wz);
        result(1, 1) = 1.0f - 2.0f * (xx + zz);
        result(1, 2) = 2.0f * (yz - wx);
        result(2, 0) = 2.0f * (xz - wy);
        result(2, 1) = 2.0f * (yz + wx);
        result(2, 2) = 1.0f - 2.0f * (xx + yy);
        return result;
    }

    constexpr float& operator()(std::size_t row, std::size_t column)
    {
        return elements[column * 4 + row];
    }
    constexpr float operator()(std::size_t row, std::size_t column) const
    {
        return elements[column * 4 + row];
    }

    constexpr Mat4 operator*(const Mat4& rhs) const
    {
        Mat4 result;
        for (std::size_t column = 0; column < 4; ++column)
        {
            for (std::size_t row = 0; row < 4; ++row)
            {
                result(row, column) = 0.0f;
                for (std::size_t inner = 0; inner < 4; ++inner)
                {
                    result(row, column) += (*this)(row, inner) * rhs(inner, column);
                }
            }
        }
        return result;
    }

    constexpr Vec3 transformPoint(const Vec3& point) const
    {
        const float x = (*this)(0, 0) * point.x + (*this)(0, 1) * point.y +
                        (*this)(0, 2) * point.z + (*this)(0, 3);
        const float y = (*this)(1, 0) * point.x + (*this)(1, 1) * point.y +
                        (*this)(1, 2) * point.z + (*this)(1, 3);
        const float z = (*this)(2, 0) * point.x + (*this)(2, 1) * point.y +
                        (*this)(2, 2) * point.z + (*this)(2, 3);
        const float w = (*this)(3, 0) * point.x + (*this)(3, 1) * point.y +
                        (*this)(3, 2) * point.z + (*this)(3, 3);
        return w == 0.0f || w == 1.0f ? Vec3{x, y, z} : Vec3{x / w, y / w, z / w};
    }

    constexpr Vec3 transformDirection(const Vec3& direction) const
    {
        return {(*this)(0, 0) * direction.x + (*this)(0, 1) * direction.y +
                    (*this)(0, 2) * direction.z,
                (*this)(1, 0) * direction.x + (*this)(1, 1) * direction.y +
                    (*this)(1, 2) * direction.z,
                (*this)(2, 0) * direction.x + (*this)(2, 1) * direction.y +
                    (*this)(2, 2) * direction.z};
    }
};
} // namespace motor
