#pragma once

#include <motor/Camera3D.hpp>
#include <motor/Components3D.hpp>

#include <algorithm>
#include <array>
#include <cmath>

namespace motor
{
// An axis-aligned box in 3D space, described by inclusive minimum and maximum
// corners.
struct AABB3D
{
    Vec3 minimum{};
    Vec3 maximum{};

    // Return a conservative world-space axis-aligned box after the complete
    // entity transform has been applied to this local box.
    AABB3D transformed(const CTransform3D& transform) const
    {
        const Mat4 model = transform.modelMatrix();
        const Vec3 first = model.transformPoint(minimum);
        AABB3D result{first, first};
        for (int corner = 1; corner < 8; ++corner)
        {
            const Vec3 point = model.transformPoint(
                {(corner & 1) ? maximum.x : minimum.x,
                 (corner & 2) ? maximum.y : minimum.y,
                 (corner & 4) ? maximum.z : minimum.z});
            result.minimum.x = std::min(result.minimum.x, point.x);
            result.minimum.y = std::min(result.minimum.y, point.y);
            result.minimum.z = std::min(result.minimum.z, point.z);
            result.maximum.x = std::max(result.maximum.x, point.x);
            result.maximum.y = std::max(result.maximum.y, point.y);
            result.maximum.z = std::max(result.maximum.z, point.z);
        }
        return result;
    }
};

// A camera's six clipping planes for a specific viewport. Boxes touching or
// crossing a plane intersect the frustum.
class ViewFrustum3D
{
public:
    ViewFrustum3D(const Camera3D& camera, int viewportWidth, int viewportHeight)
    {
        if (viewportWidth <= 0 || viewportHeight <= 0)
        {
            valid_ = false;
            return;
        }
        const Mat4 clip = camera.projectionMatrix(viewportWidth, viewportHeight) *
                          camera.viewMatrix();
        planes_ = {{{clip(3, 0) + clip(0, 0), clip(3, 1) + clip(0, 1),
                     clip(3, 2) + clip(0, 2), clip(3, 3) + clip(0, 3)},
                    {clip(3, 0) - clip(0, 0), clip(3, 1) - clip(0, 1),
                     clip(3, 2) - clip(0, 2), clip(3, 3) - clip(0, 3)},
                    {clip(3, 0) + clip(1, 0), clip(3, 1) + clip(1, 1),
                     clip(3, 2) + clip(1, 2), clip(3, 3) + clip(1, 3)},
                    {clip(3, 0) - clip(1, 0), clip(3, 1) - clip(1, 1),
                     clip(3, 2) - clip(1, 2), clip(3, 3) - clip(1, 3)},
                    {clip(3, 0) + clip(2, 0), clip(3, 1) + clip(2, 1),
                     clip(3, 2) + clip(2, 2), clip(3, 3) + clip(2, 3)},
                    {clip(3, 0) - clip(2, 0), clip(3, 1) - clip(2, 1),
                     clip(3, 2) - clip(2, 2), clip(3, 3) - clip(2, 3)}}};
        // Matrix extraction subtracts nearly equal values for a distant far
        // plane. Use camera-space distances directly for stable depth limits.
        const Vec3 forward = camera.orientation().rotate({0.0f, 0.0f, -1.0f});
        const Vec3 position = camera.position();
        const float cameraDepth = forward.x * position.x +
                                  forward.y * position.y +
                                  forward.z * position.z;
        planes_[4] = {forward.x, forward.y, forward.z,
                      -cameraDepth - camera.nearPlane()};
        planes_[5] = {-forward.x, -forward.y, -forward.z,
                      cameraDepth + camera.farPlane()};
        for (Plane& plane : planes_)
        {
            const float length = std::sqrt(plane[0] * plane[0] +
                                           plane[1] * plane[1] +
                                           plane[2] * plane[2]);
            if (length > 0.0f)
            {
                for (float& component : plane)
                {
                    component /= length;
                }
            }
        }
    }

    bool intersects(const AABB3D& bounds) const
    {
        if (!valid_)
        {
            return true;
        }
        for (const Plane& plane : planes_)
        {
            const Vec3 positive{
                plane[0] >= 0.0f ? bounds.maximum.x : bounds.minimum.x,
                plane[1] >= 0.0f ? bounds.maximum.y : bounds.minimum.y,
                plane[2] >= 0.0f ? bounds.maximum.z : bounds.minimum.z};
            if (plane[0] * positive.x + plane[1] * positive.y +
                    plane[2] * positive.z + plane[3] < -1.0e-5f)
            {
                return false;
            }
        }
        return true;
    }

    bool intersects(const AABB3D& localBounds,
                    const CTransform3D& transform) const
    {
        return intersects(localBounds.transformed(transform));
    }

private:
    using Plane = std::array<float, 4>;
    std::array<Plane, 6> planes_{};
    bool valid_ = true;
};
} // namespace motor
