#pragma once

#include <motor/RenderTypes.hpp>
#include <motor/ViewFrustum3D.hpp>
#include <motor/math/Vec3.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <stdexcept>
#include <utility>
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

// Per-draw vertex-color multiplier. This value owns no renderer resources;
// default construction preserves the mesh's original vertex colours.
struct Material3D
{
    Color tint{};
    bool lightingEnabled = false;
    float ambient = 0.2f;
    float directional = 0.8f;
    // Direction from a surface toward the directional light, in world space.
    Vec3 lightDirection{0.0f, 0.0f, 1.0f};
    // Shadowing is independent of lighting and disabled for existing materials.
    bool shadowsEnabled = false;
};

// Identifies a linked custom shader owned by a Renderer3D. This value does not
// own the OpenGL program and becomes invalid after releaseShader.
struct ShaderHandle
{
    std::uint32_t value = 0;

    constexpr ShaderHandle() = default;
    constexpr explicit ShaderHandle(std::uint32_t id) : value(id) {}

    friend constexpr bool operator==(ShaderHandle, ShaderHandle) = default;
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

// The rendered terrain triangle at a horizontal query position. Inclination
// is the angle from world-up, in radians.
struct HeightfieldGroundFace
{
    float height = 0.0f;
    Vec3 normal{0.0f, 1.0f, 0.0f};
    float inclinationRadians = 0.0f;
};

// A renderer-independent Terrain chunk. Geometry and bounds are local to the
// chunk; placement is the chunk origin in the Heightfield's coordinate space.
struct TerrainChunk
{
    Geometry3D geometry;
    Vec3 placement;
    AABB3D bounds;
};

namespace detail
{
inline double placedHeightfieldSample(float origin, float spacing,
                                      std::size_t index)
{
    return static_cast<double>(origin + static_cast<float>(index) * spacing);
}

inline std::size_t placedHeightfieldCellIndex(float origin, float spacing,
                                              std::size_t count,
                                              double coordinate)
{
    std::size_t low = 0;
    std::size_t high = count;
    while (low < high)
    {
        const std::size_t middle = low + (high - low) / 2;
        if (placedHeightfieldSample(origin, spacing, middle) <= coordinate)
            low = middle + 1;
        else
            high = middle;
    }
    return low == count ? count - 2 : low - 1;
}

struct HeightfieldChunkDimensions
{
    std::size_t cellsX;
    std::size_t cellsZ;
    std::size_t chunksX;
    std::size_t chunksZ;
};

inline void validateHeightfieldShape(const Heightfield& heightfield)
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
    const float maxX = static_cast<float>(heightfield.columns - 1) * heightfield.spacing;
    const float maxZ = static_cast<float>(heightfield.rows - 1) * heightfield.spacing;
    if (!std::isfinite(maxX) || !std::isfinite(maxZ))
    {
        throw std::length_error("Heightfield positions exceed the supported coordinate range");
    }
}

inline void validateHeightfield(const Heightfield& heightfield)
{
    validateHeightfieldShape(heightfield);
    for (const float elevation : heightfield.elevations)
        if (!std::isfinite(elevation))
            throw std::invalid_argument("Heightfield elevations must be finite");
}

inline HeightfieldChunkDimensions heightfieldChunkDimensions(
    const Heightfield& heightfield, std::size_t chunkSize)
{
    if (chunkSize == 0)
        throw std::invalid_argument("Heightfield chunk size must be positive");
    const std::size_t cellsX = heightfield.columns - 1;
    const std::size_t cellsZ = heightfield.rows - 1;
    return {cellsX, cellsZ, (cellsX - 1) / chunkSize + 1,
            (cellsZ - 1) / chunkSize + 1};
}

// Generates one chunk by zero-based chunk column and row. The default chunk
// spans at most 100 cells on either axis and retains a shared edge sample.
inline TerrainChunk makeHeightfieldChunkValidated(const Heightfield& heightfield,
                                                  std::size_t chunkColumn,
                                                  std::size_t chunkRow,
                                                  std::size_t chunkSize,
                                                  Vec3 placement = {})
{
    const auto dimensions = heightfieldChunkDimensions(heightfield, chunkSize);
    const std::size_t cellsX = dimensions.cellsX;
    const std::size_t cellsZ = dimensions.cellsZ;
    if (chunkColumn >= dimensions.chunksX || chunkRow >= dimensions.chunksZ)
    {
        throw std::out_of_range("Heightfield chunk coordinates are outside the grid");
    }

    const std::size_t startColumn = chunkColumn * chunkSize;
    const std::size_t startRow = chunkRow * chunkSize;
    const std::size_t chunkColumns = std::min(chunkSize, cellsX - startColumn) + 1;
    const std::size_t chunkRows = std::min(chunkSize, cellsZ - startRow) + 1;
    if (chunkColumns > std::numeric_limits<std::uint32_t>::max() / chunkRows)
    {
        throw std::length_error("Heightfield chunk exceeds supported index counts");
    }
    const std::size_t vertexCount = chunkColumns * chunkRows;
    const std::size_t cellCount = (chunkColumns - 1) * (chunkRows - 1);
    if (cellCount > std::numeric_limits<std::size_t>::max() / 6)
    {
        throw std::length_error("Heightfield chunk exceeds supported index counts");
    }

    TerrainChunk chunk;
    chunk.placement = {static_cast<float>(startColumn) * heightfield.spacing,
                       0.0f,
                       static_cast<float>(startRow) * heightfield.spacing};
    if (!std::isfinite(placement.x) || !std::isfinite(placement.y) ||
        !std::isfinite(placement.z) || !std::isfinite(chunk.placement.x) ||
        !std::isfinite(chunk.placement.z))
    {
        throw std::length_error("Heightfield placement exceeds the supported coordinate range");
    }
    const float chunkWorldX = placement.x + chunk.placement.x;
    const float chunkWorldZ = placement.z + chunk.placement.z;
    if (!std::isfinite(chunkWorldX) || !std::isfinite(chunkWorldZ))
        throw std::length_error("Placed Heightfield chunk exceeds the supported coordinate range");
    chunk.geometry.vertices.reserve(vertexCount);
    chunk.geometry.indices.reserve(cellCount * 6);
    constexpr Color white{255, 255, 255, 255};
    float minY = std::numeric_limits<float>::max();
    float maxY = std::numeric_limits<float>::lowest();
    for (std::size_t row = 0; row < chunkRows; ++row)
    {
        for (std::size_t column = 0; column < chunkColumns; ++column)
        {
            // Subtract the same rounded global origin used by placement so
            // adjacent local edges reconstruct the exact same world sample.
            const float worldX = placement.x +
                static_cast<float>(startColumn + column) * heightfield.spacing;
            const float worldZ = placement.z +
                static_cast<float>(startRow + row) * heightfield.spacing;
            const float x = worldX - chunkWorldX;
            const float z = worldZ - chunkWorldZ;
            const float elevation = heightfield.elevations[
                (startRow + row) * heightfield.columns + startColumn + column];
            minY = std::min(minY, elevation);
            maxY = std::max(maxY, elevation);
            chunk.geometry.vertices.push_back({{x, elevation, z}, white});
        }
    }
    for (std::size_t row = 0; row + 1 < chunkRows; ++row)
    {
        for (std::size_t column = 0; column + 1 < chunkColumns; ++column)
        {
            const auto upperLeft = static_cast<std::uint32_t>(row * chunkColumns + column);
            const auto upperRight = upperLeft + 1;
            const auto lowerLeft = static_cast<std::uint32_t>((row + 1) * chunkColumns + column);
            const auto lowerRight = lowerLeft + 1;
            chunk.geometry.indices.insert(chunk.geometry.indices.end(),
                                          {upperLeft, lowerLeft, lowerRight,
                                           upperLeft, lowerRight, upperRight});
        }
    }
    chunk.bounds = {{0.0f, minY, 0.0f},
                    {chunk.geometry.vertices[chunkColumns - 1].position.x,
                     maxY,
                     chunk.geometry.vertices[(chunkRows - 1) * chunkColumns].position.z}};
    return chunk;
}
} // namespace detail

inline TerrainChunk makeHeightfieldChunk(const Heightfield& heightfield,
                                         std::size_t chunkColumn,
                                         std::size_t chunkRow,
                                         std::size_t chunkSize = 100,
                                         Vec3 placement = {})
{
    detail::validateHeightfield(heightfield);
    return detail::makeHeightfieldChunkValidated(heightfield, chunkColumn, chunkRow,
                                                 chunkSize, placement);
}

inline TerrainChunk makeHeightfieldChunk(const Heightfield& heightfield,
                                         std::size_t chunkColumn,
                                         std::size_t chunkRow,
                                         Vec3 placement,
                                         std::size_t chunkSize = 100)
{
    return makeHeightfieldChunk(heightfield, chunkColumn, chunkRow,
                                chunkSize, placement);
}

// Generates chunks in row-major order (chunk columns vary fastest).
inline std::vector<TerrainChunk> makeHeightfieldChunks(const Heightfield& heightfield,
                                                        std::size_t chunkSize = 100,
                                                        Vec3 placement = {})
{
    detail::validateHeightfield(heightfield);
    const auto dimensions = detail::heightfieldChunkDimensions(heightfield, chunkSize);
    if (dimensions.chunksX > std::numeric_limits<std::size_t>::max() / dimensions.chunksZ)
    {
        throw std::length_error("Heightfield chunk count overflow");
    }
    std::vector<TerrainChunk> chunks;
    chunks.reserve(dimensions.chunksX * dimensions.chunksZ);
    for (std::size_t row = 0; row < dimensions.chunksZ; ++row)
    {
        for (std::size_t column = 0; column < dimensions.chunksX; ++column)
        {
            chunks.push_back(detail::makeHeightfieldChunkValidated(
                heightfield, column, row, chunkSize, placement));
        }
    }
    return chunks;
}

inline std::vector<TerrainChunk> makeHeightfieldChunks(const Heightfield& heightfield,
                                                        Vec3 placement,
                                                        std::size_t chunkSize = 100)
{
    return makeHeightfieldChunks(heightfield, chunkSize, placement);
}

// Converts a Game-owned Heightfield into white, indexed geometry in local space.
// The source elevations remain owned and unchanged by the caller.
inline Geometry3D makeHeightfieldGeometry(const Heightfield& heightfield,
                                          Vec3 placement = {})
{
    detail::validateHeightfield(heightfield);
    const std::size_t regionSize = std::max(heightfield.columns - 1,
                                            heightfield.rows - 1);
    return detail::makeHeightfieldChunkValidated(heightfield, 0, 0, regionSize,
                                                 placement).geometry;
}

// Returns the rendered terrain face at a world-space horizontal position.
// The Heightfield is laid out from placement along +X and +Z. Positions on
// the outer sample edges are included; positions outside the grid return nullopt.
inline std::optional<HeightfieldGroundFace> heightfieldGroundFace(
    const Heightfield& heightfield, double worldX, double worldZ, Vec3 placement = {})
{
    detail::validateHeightfieldShape(heightfield);
    if (!std::isfinite(worldX) || !std::isfinite(worldZ) ||
        !std::isfinite(placement.x) || !std::isfinite(placement.y) ||
        !std::isfinite(placement.z))
    {
        return std::nullopt;
    }

    const auto sampleWorldCoordinate = [spacing = heightfield.spacing](
                                          float origin, std::size_t index) {
        return detail::placedHeightfieldSample(origin, spacing, index);
    };
    const float maxWorldX = static_cast<float>(
        sampleWorldCoordinate(placement.x, heightfield.columns - 1));
    const float maxWorldZ = static_cast<float>(
        sampleWorldCoordinate(placement.z, heightfield.rows - 1));
    if (worldX < placement.x || worldZ < placement.z ||
        worldX > maxWorldX || worldZ > maxWorldZ)
    {
        return std::nullopt;
    }
    const auto cellAt = [&](float origin, std::size_t count, double query) {
        const std::size_t index = detail::placedHeightfieldCellIndex(
            origin, heightfield.spacing, count, query);
        const double first = sampleWorldCoordinate(origin, index);
        const double second = sampleWorldCoordinate(origin, index + 1);
        const double width = second - first;
        if (!(width > 0.0f))
            return std::pair<std::size_t, double>{count, 0.0};
        return std::pair<std::size_t, double>{
            index, (query - first) / width};
    };
    const auto [column, localX] = cellAt(placement.x, heightfield.columns, worldX);
    const auto [row, localZ] = cellAt(placement.z, heightfield.rows, worldZ);
    if (column >= heightfield.columns - 1 || row >= heightfield.rows - 1)
        return std::nullopt;
    const auto elevation = [&](std::size_t sampleColumn, std::size_t sampleRow) {
        return static_cast<double>(heightfield.elevations[
            sampleRow * heightfield.columns + sampleColumn]);
    };
    const double upperLeft = elevation(column, row);
    const double upperRight = elevation(column + 1, row);
    const double lowerLeft = elevation(column, row + 1);
    const double lowerRight = elevation(column + 1, row + 1);
    if (!std::isfinite(upperLeft) || !std::isfinite(upperRight) ||
        !std::isfinite(lowerLeft) || !std::isfinite(lowerRight))
        throw std::invalid_argument("Heightfield elevations must be finite");

    // Mesh generation uses triangles UL-LL-LR and UL-LR-UR. The diagonal is
    // localX == localZ, so select the exact rendered triangle at the query.
    const float cellWidthX = static_cast<float>(
        sampleWorldCoordinate(placement.x, column + 1) -
        sampleWorldCoordinate(placement.x, column));
    const float cellWidthZ = static_cast<float>(
        sampleWorldCoordinate(placement.z, row + 1) -
        sampleWorldCoordinate(placement.z, row));
    const Vec3 ul{0.0f, static_cast<float>(upperLeft), 0.0f};
    const Vec3 ur{cellWidthX, static_cast<float>(upperRight), 0.0f};
    const Vec3 ll{0.0f, static_cast<float>(lowerLeft), cellWidthZ};
    const Vec3 lr{cellWidthX, static_cast<float>(lowerRight), cellWidthZ};
    const bool lowerTriangle = localZ >= localX;
    const Vec3 a = ul;
    const Vec3 b = lowerTriangle ? ll : lr;
    const Vec3 c = lowerTriangle ? lr : ur;
    const Vec3 normal = (b - a).cross(c - a).norm();
    const double localHeight = lowerTriangle
        ? upperLeft * (1.0 - localZ) + lowerLeft * (localZ - localX) +
              lowerRight * localX
        : upperLeft * (1.0 - localX) + lowerRight * localZ +
              upperRight * (localX - localZ);
    const float height = static_cast<float>(localHeight + placement.y);
    return HeightfieldGroundFace{height, normal, std::acos(std::clamp(normal.y, -1.0f, 1.0f))};
}

inline std::optional<float> heightfieldGroundHeight(const Heightfield& heightfield,
                                                    double worldX,
                                                    double worldZ,
                                                    Vec3 placement = {})
{
    const auto face = heightfieldGroundFace(heightfield, worldX, worldZ, placement);
    if (!face)
        return std::nullopt;
    return face->height;
}

} // namespace motor
