#pragma once

#include <motor/Components3D.hpp>
#include <motor/ECS.hpp>
#include <motor/ViewFrustum3D.hpp>

namespace motor
{
// Submit every entity with both a 3D transform and mesh to a draw target.
// A target provides draw(MeshHandle, const Mat4&); camera setup remains owned
// by the caller so this operation can be used independently of a view.
template<typename Offset, typename DrawTarget>
void submitWorld3D(const ECS<Offset>& world, DrawTarget& target)
{
    for (const auto& [entity, mesh, transform] :
         world.template constView<CMesh, CTransform3D>())
    {
        (void)entity;
        target.draw(mesh.mesh, transform.modelMatrix());
    }
}

// Submit bounded entities only when their transformed bounds intersect the
// supplied camera frustum. Entities without CBounds3D remain visible.
template<typename Offset, typename DrawTarget>
void submitWorld3D(const ECS<Offset>& world, DrawTarget& target,
                   const ViewFrustum3D& frustum)
{
    for (const auto& [entity, mesh, transform] :
         world.template constView<CMesh, CTransform3D>())
    {
        if (world.template hasComponent<CBounds3D>(entity))
        {
            const auto& bounds = world.template getComponent<CBounds3D>(entity);
            if (!frustum.intersects(AABB3D{bounds.minimum, bounds.maximum},
                                    transform))
            {
                continue;
            }
        }
        target.draw(mesh.mesh, transform.modelMatrix());
    }
}

} // namespace motor
