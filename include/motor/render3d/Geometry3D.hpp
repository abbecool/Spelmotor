#pragma once

#include <motor/RenderTypes.hpp>
#include <motor/math/Vec3.hpp>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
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


// A rectangular row-major grid of elevations in meters. Samples are indexed as
// row * columns + column, with rows advancing along +Z and columns along +X.
struct Heightfield
{
    std::size_t columns = 0;
    std::size_t rows = 0;
    std::vector<float> elevations;
    float spacing = 1.0f;
};

// Converts a Game-owned Heightfield into white, indexed geometry in local space.
// The source elevations remain owned and unchanged by the caller.
inline Geometry3D makeHeightfieldGeometry(const Heightfield& heightfield)
{
    if (heightfield.columns < 2 || heightfield.rows < 2)
    {
        throw std::invalid_argument("Heightfield must have at least two samples per axis");
    }
    if (!std::isfinite(heightfield.spacing) || heightfield.spacing <= 0.0f)
    {
        throw std::invalid_argument("Heightfield spacing must be positive and finite");
    }
    if (heightfield.columns > std::numeric_limits<std::size_t>::max() / heightfield.rows)
    {
        throw std::length_error("Heightfield sample dimensions overflow");
    }

    const std::size_t vertexCount = heightfield.columns * heightfield.rows;
    if (heightfield.elevations.size() != vertexCount)
    {
        throw std::invalid_argument("Heightfield elevation count must match its dimensions");
    }
    if (vertexCount > std::numeric_limits<std::uint32_t>::max() ||
        heightfield.columns - 1 > std::numeric_limits<std::size_t>::max() / (heightfield.rows - 1))
    {
        throw std::length_error("Heightfield geometry exceeds supported index counts");
    }
    const std::size_t cellCount = (heightfield.columns - 1) * (heightfield.rows - 1);
    if (cellCount > std::numeric_limits<std::size_t>::max() / 6)
    {
        throw std::length_error("Heightfield geometry exceeds supported index counts");
    }

    for (const float elevation : heightfield.elevations)
    {
        if (!std::isfinite(elevation))
        {
            throw std::invalid_argument("Heightfield elevations must be finite");
        }
    }
    const float maxX = static_cast<float>(heightfield.columns - 1) * heightfield.spacing;
    const float maxZ = static_cast<float>(heightfield.rows - 1) * heightfield.spacing;
    if (!std::isfinite(maxX) || !std::isfinite(maxZ))
    {
        throw std::length_error("Heightfield positions exceed the supported coordinate range");
    }

    Geometry3D geometry;
    geometry.vertices.reserve(vertexCount);
    geometry.indices.reserve(cellCount * 6);
    constexpr Color white{255, 255, 255, 255};
    for (std::size_t row = 0; row < heightfield.rows; ++row)
    {
        for (std::size_t column = 0; column < heightfield.columns; ++column)
        {
            const float x = static_cast<float>(column) * heightfield.spacing;
            const float z = static_cast<float>(row) * heightfield.spacing;

            const float elevation = heightfield.elevations[row * heightfield.columns + column];
            geometry.vertices.push_back({{x, elevation, z}, white});
        }
    }

    for (std::size_t row = 0; row + 1 < heightfield.rows; ++row)
    {
        for (std::size_t column = 0; column + 1 < heightfield.columns; ++column)
        {
            const auto upperLeft = static_cast<std::uint32_t>(row * heightfield.columns + column);
            const auto upperRight = upperLeft + 1;
            const auto lowerLeft = static_cast<std::uint32_t>((row + 1) * heightfield.columns + column);
            const auto lowerRight = lowerLeft + 1;
            // Both triangles share the upper-left to lower-right diagonal and
            // use counter-clockwise winding when viewed from above.
            geometry.indices.insert(geometry.indices.end(),
                                    {upperLeft, lowerLeft, lowerRight,
                                     upperLeft, lowerRight, upperRight});
        }
    }
    return geometry;
}

} // namespace motor
