#pragma once

#include <motor/math/Mat4.hpp>

#include <cmath>
#include <stdexcept>

namespace motor
{

// Builds a texel-stable directional shadow projection around a viewer. The
// projection covers a square in light space and a symmetric depth interval;
// shadow sampling fades to unshadowed directional light at the square edge.
class DirectionalShadowCoverage3D
{
public:
    static constexpr int defaultMapResolution = 4096;
    static constexpr float defaultWorldExtent = 300.0f;
    static constexpr float defaultDepthExtent = 1200.0f;

    explicit DirectionalShadowCoverage3D(
        float worldExtent = defaultWorldExtent,
        float depthExtent = defaultDepthExtent)
        : worldExtent_(worldExtent), depthExtent_(depthExtent)
    {
        if (!std::isfinite(worldExtent_) || worldExtent_ <= 0.0f ||
            !std::isfinite(depthExtent_) || depthExtent_ <= 0.0f)
            throw std::invalid_argument(
                "Directional shadow coverage extents must be finite and positive.");
    }

    [[nodiscard]] constexpr int mapResolution() const noexcept
    {
        return defaultMapResolution;
    }

    [[nodiscard]] constexpr float worldExtent() const noexcept
    {
        return worldExtent_;
    }

    [[nodiscard]] constexpr float depthExtent() const noexcept
    {
        return depthExtent_;
    }

    [[nodiscard]] constexpr float texelWorldSize() const noexcept
    {
        return worldExtent_ / static_cast<float>(defaultMapResolution);
    }

    // lightDirection points from a shaded surface toward the light, matching
    // Material3D. The view follows the viewer in the two map axes, snapped to
    // one shadow texel to avoid swimming during sub-texel camera motion.
    [[nodiscard]] Mat4 lightViewProjection(
        const Vec3& viewerPosition, const Vec3& lightDirection) const
    {
        if (!std::isfinite(viewerPosition.x) ||
            !std::isfinite(viewerPosition.y) ||
            !std::isfinite(viewerPosition.z))
            throw std::invalid_argument(
                "Directional shadow viewer position must be finite.");

        const Vec3 toLight = lightDirection.norm();
        if (toLight.length() == 0.0f || !std::isfinite(toLight.x) ||
            !std::isfinite(toLight.y) || !std::isfinite(toLight.z))
            throw std::invalid_argument(
                "Directional shadow light direction must be finite and non-zero.");

        const Vec3 forward = toLight * -1.0f;
        const Vec3 worldUp = std::abs(forward.dot({0.0f, 1.0f, 0.0f})) > 0.98f
            ? Vec3{0.0f, 0.0f, 1.0f}
            : Vec3{0.0f, 1.0f, 0.0f};
        const Vec3 right = forward.cross(worldUp).norm();
        const Vec3 up = right.cross(forward).norm();

        const float texelSize = texelWorldSize();
        const auto snap = [texelSize](float value) {
            return std::floor(value / texelSize + 0.5f) * texelSize;
        };
        const float centerRight = snap(right.dot(viewerPosition));
        const float centerUp = snap(up.dot(viewerPosition));
        const float centerDepth = toLight.dot(viewerPosition);
        const float xyScale = 2.0f / worldExtent_;
        const float depthScale = 2.0f / depthExtent_;

        Mat4 result;
        result.elements.fill(0.0f);
        result(0, 0) = right.x * xyScale;
        result(0, 1) = right.y * xyScale;
        result(0, 2) = right.z * xyScale;
        result(0, 3) = -centerRight * xyScale;
        result(1, 0) = up.x * xyScale;
        result(1, 1) = up.y * xyScale;
        result(1, 2) = up.z * xyScale;
        result(1, 3) = -centerUp * xyScale;
        result(2, 0) = -toLight.x * depthScale;
        result(2, 1) = -toLight.y * depthScale;
        result(2, 2) = -toLight.z * depthScale;
        result(2, 3) = centerDepth * depthScale;
        result(3, 3) = 1.0f;
        return result;
    }

private:
    float worldExtent_;
    float depthExtent_;
};

} // namespace motor
