#pragma once

#include <motor/Camera3D.hpp>
#include <motor/Components3D.hpp>
#include <motor/render3d/Geometry3D.hpp>

namespace motor
{

// Optional 3D rendering access available when Engine uses the OpenGL driver.
class Renderer3D
{
public:
    virtual ~Renderer3D() = default;
    virtual void beginPass() = 0;
    virtual void endPass() = 0;
    virtual MeshHandle createBox() = 0;
    virtual MeshHandle createPlane() = 0;
    virtual MeshHandle createMesh(const Geometry3D& geometry) = 0;
    virtual void releaseMesh(MeshHandle mesh) = 0;
    virtual void setCamera(const Camera3D& camera) = 0;
    virtual void draw(MeshHandle mesh, const Mat4& model) = 0;
    void draw(MeshHandle mesh, const CTransform3D& transform)
    {
        draw(mesh, transform.modelMatrix());
    }
};

} // namespace motor
