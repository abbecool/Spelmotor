#pragma once

#include <motor/Camera3D.hpp>
#include <motor/Components3D.hpp>
#include <motor/render3d/Geometry3D.hpp>

#include <cstdint>
#include <utility>

namespace motor
{

// Successful indexed draws submitted through Renderer3D since the latest
// Engine::beginFrame call. 2D rendering is not included.
struct RenderStats3D
{
    std::uint64_t drawCalls = 0;
    std::uint64_t submittedIndices = 0;
    std::uint64_t triangles = 0;
};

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
    virtual ShaderHandle createShader(const char* vertexSource,
                                      const char* fragmentSource) = 0;
    virtual void releaseShader(ShaderHandle shader) = 0;
    virtual void setCamera(const Camera3D& camera) = 0;
    virtual void draw(MeshHandle mesh, const Mat4& model) = 0;
    virtual void draw(MeshHandle mesh, const Mat4& model,
                      const Material3D& material) = 0;
    // Render meshes into the renderer-owned directional depth target. The
    // preview is an optional screen-space diagnostic drawn inside beginPass.
    virtual void beginShadowDepthPass(const Mat4& lightViewProjection) = 0;
    virtual void drawShadowDepth(MeshHandle mesh, const Mat4& model) = 0;
    virtual void endShadowDepthPass() = 0;
    virtual void drawShadowDepthPreview(int x, int y, int width, int height) = 0;
    virtual std::pair<int, int> shadowDepthTargetSize() const = 0;
    void drawShadowDepth(MeshHandle mesh, const CTransform3D& transform)
    {
        drawShadowDepth(mesh, transform.modelMatrix());
    }
    virtual RenderStats3D stats() const = 0;
    void draw(MeshHandle mesh, const CTransform3D& transform)
    {
        draw(mesh, transform.modelMatrix());
    }
    void draw(MeshHandle mesh, const CTransform3D& transform,
              const Material3D& material)
    {
        draw(mesh, transform.modelMatrix(), material);
    }
};

} // namespace motor
