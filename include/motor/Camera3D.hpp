#pragma once

#include <motor/math/Mat4.hpp>
#include <motor/math/Quaternion.hpp>

#include <cmath>

namespace motor
{
// Standalone perspective view using the engine's right-handed, Y-up convention.
class Camera3D
{
public:
    constexpr const Vec3& position() const { return position_; }
    constexpr const Quaternion& orientation() const { return orientation_; }
    constexpr float fieldOfViewDegrees() const { return fieldOfViewDegrees_; }
    constexpr float nearPlane() const { return nearPlane_; }
    constexpr float farPlane() const { return farPlane_; }

    constexpr void setPosition(const Vec3& position) { position_ = position; }
    void setOrientation(const Quaternion& orientation)
    {
        orientation_ = orientation.normalized();
    }

    void setPerspective(float verticalFieldOfViewDegrees, float nearPlane,
                        float farPlane)
    {
        if (verticalFieldOfViewDegrees > 0.0f &&
            verticalFieldOfViewDegrees < 180.0f && nearPlane > 0.0f &&
            farPlane > nearPlane)
        {
            fieldOfViewDegrees_ = verticalFieldOfViewDegrees;
            nearPlane_ = nearPlane;
            farPlane_ = farPlane;
        }
    }

    // Aim toward a world-space point, retaining the current pose for a zero direction.
    void lookAt(const Vec3& target)
    {
        const Vec3 direction = (target - position_).norm();
        if (direction.length() == 0.0f)
        {
            return;
        }
        constexpr float radiansToDegrees = 57.29577951308232f;
        const float yaw = std::atan2(-direction.x, -direction.z) * radiansToDegrees;
        const float pitch = std::asin(direction.y) * radiansToDegrees;
        orientation_ = Quaternion::fromAxisAngleDegrees({0.0f, 1.0f, 0.0f}, yaw) *
                       Quaternion::fromAxisAngleDegrees({1.0f, 0.0f, 0.0f}, pitch);
    }

    Mat4 viewMatrix() const
    {
        return Mat4::rotation(orientation_.inverse()) *
               Mat4::translation({-position_.x, -position_.y, -position_.z});
    }

    Mat4 projectionMatrix(float aspectRatio) const
    {
        if (!(aspectRatio > 0.0f) || !std::isfinite(aspectRatio))
        {
            return Mat4::identity();
        }
        constexpr float degreesToRadians = 0.01745329251994329577f;
        const float focalLength = 1.0f /
            std::tan(fieldOfViewDegrees_ * degreesToRadians * 0.5f);
        Mat4 projection;
        projection.elements.fill(0.0f);
        projection(0, 0) = focalLength / aspectRatio;
        projection(1, 1) = focalLength;
        projection(2, 2) = (farPlane_ + nearPlane_) / (nearPlane_ - farPlane_);
        projection(2, 3) = (2.0f * farPlane_ * nearPlane_) /
                           (nearPlane_ - farPlane_);
        projection(3, 2) = -1.0f;
        return projection;
    }

    Mat4 projectionMatrix(int width, int height) const
    {
        if (width <= 0 || height <= 0)
        {
            return Mat4::identity();
        }
        return projectionMatrix(static_cast<float>(width) /
                                static_cast<float>(height));
    }

private:
    Vec3 position_{};
    Quaternion orientation_{};
    float fieldOfViewDegrees_ = 60.0f;
    float nearPlane_ = 0.1f;
    float farPlane_ = 1000.0f;
};
} // namespace motor
