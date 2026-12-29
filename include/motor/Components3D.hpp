#pragma once

#include <cstdint>

namespace motor
{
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
} // namespace motor
