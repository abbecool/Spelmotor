#pragma once

#include <motor/RenderTypes.hpp>
#include <motor/math/Vec3.hpp>

#include <cstdint>
#include <vector>

namespace motor
{

struct Vertex3D
{
    Vec3 position;
    Color color;
};

struct Geometry3D
{
    std::vector<Vertex3D> vertices;
    std::vector<std::uint32_t> indices;
};

// Returns a one-meter box centered at the origin, with a solid color per face.
inline Geometry3D makeBoxGeometry()
{
    constexpr float low = -0.5f;
    constexpr float high = 0.5f;
    constexpr Color colors[] = {
        {220, 70, 70, 255},  {70, 180, 90, 255},  {70, 110, 220, 255},
        {220, 180, 60, 255}, {180, 70, 200, 255}, {60, 190, 200, 255}};
    constexpr Vec3 positions[6][4] = {
        {{low, low, low}, {low, high, low}, {high, high, low}, {high, low, low}},
        {{low, low, high}, {high, low, high}, {high, high, high}, {low, high, high}},
        {{high, low, low}, {high, high, low}, {high, high, high}, {high, low, high}},
        {{low, low, low}, {low, low, high}, {low, high, high}, {low, high, low}},
        {{low, high, low}, {low, high, high}, {high, high, high}, {high, high, low}},
        {{low, low, low}, {high, low, low}, {high, low, high}, {low, low, high}}};

    Geometry3D geometry;
    geometry.vertices.reserve(24);
    geometry.indices.reserve(36);
    for (std::uint32_t face = 0; face < 6; ++face)
    {
        const auto first = face * 4;
        for (const Vec3& position : positions[face])
        {
            geometry.vertices.push_back({position, colors[face]});
        }
        geometry.indices.insert(geometry.indices.end(),
                                {first, first + 1, first + 2,
                                 first, first + 2, first + 3});
    }
    return geometry;
}

// Returns a one-meter square in the XZ plane at Y = 0, facing +Y.
inline Geometry3D makePlaneGeometry()
{
    constexpr Color color{110, 150, 100, 255};
    return Geometry3D{
        {{{-0.5f, 0.0f, -0.5f}, color},
         {{-0.5f, 0.0f, 0.5f}, color},
         {{0.5f, 0.0f, 0.5f}, color},
         {{0.5f, 0.0f, -0.5f}, color}},
        {0, 1, 2, 0, 2, 3}};
}

} // namespace motor
