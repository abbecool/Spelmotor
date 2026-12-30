#pragma once

#include <cstdint>
#include <motor/math/Mat4.hpp>
#include <motor/math/Quaternion.hpp>
#include <motor/math/Vec3.hpp>

namespace motor
{
// Position, orientation and nonuniform scale for an entity in 3D space.
struct CTransform3D
{
    Vec3 position{};
    Quaternion rotation{};
    Vec3 scale{1.0f, 1.0f, 1.0f};

    Mat4 modelMatrix() const
    {
        return Mat4::translation(position) * Mat4::rotation(rotation) *
               Mat4::scale(scale);
    }
};

// Identifies geometry owned by a renderer. This value does not own the mesh.
struct MeshHandle
{
    std::uint32_t value = 0;

    constexpr MeshHandle() = default;
    constexpr explicit MeshHandle(std::uint32_t id) : value(id) {}

    friend constexpr bool operator==(MeshHandle, MeshHandle) = default;
};

// Associates an entity with renderer-owned geometry by identity only.
struct CMesh
{
    MeshHandle mesh{};

    constexpr CMesh() = default;
    constexpr explicit CMesh(MeshHandle handle) : mesh(handle) {}
};

// Optional local-space axis-aligned bounds for visibility filtering. Entities
// without this component are submitted unconditionally.
struct CBounds3D
{
    Vec3 minimum{};
    Vec3 maximum{};
};

} // namespace motor
