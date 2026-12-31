#pragma once

#include <motor/Camera3D.hpp>
#include <motor/Components3D.hpp>
#include <motor/render3d/Geometry3D.hpp>

#include <cstdint>
#include <string>
#include <utility>
#include <variant>
#include <vector>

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

// Named values supplied to an OpenGL custom shader for one draw.
class ShaderParameters
{
public:
    using Value = std::variant<float, int, Vec3, Mat4>;
    struct Entry { std::string name; Value value; };

    ShaderParameters& set(std::string name, float value)
    { return put(std::move(name), value); }
    ShaderParameters& set(std::string name, int value)
    { return put(std::move(name), value); }
    ShaderParameters& set(std::string name, Vec3 value)
    { return put(std::move(name), value); }
    ShaderParameters& set(std::string name, Mat4 value)
    { return put(std::move(name), value); }
    const std::vector<Entry>& entries() const { return m_entries; }

private:
    std::vector<Entry> m_entries;
    template<typename T>
    ShaderParameters& put(std::string name, T value)
    {
        for (auto& entry : m_entries)
            if (entry.name == name) { entry.value = value; return *this; }
        m_entries.push_back({std::move(name), value});
        return *this;
    }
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
    // Draw with a Game-owned custom shader. If present, the program receives
    // column-major uView, uProjection and uModel mat4 uniforms. A shader is
    // selected for this draw only; later draw calls use their requested path.
    virtual void draw(MeshHandle mesh, const Mat4& model, ShaderHandle shader,
                      const ShaderParameters& parameters = {}) = 0;
    // Draw a custom-shader background. The shader must emit far clip depth
    // (clip-space z == w). The renderer keeps depth testing enabled, disables
    // depth writes, and restores the prior depth function and write mask.
    virtual void drawBackground(MeshHandle mesh, const Mat4& model,
                                ShaderHandle shader,
                                const ShaderParameters& parameters = {}) = 0;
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
    void draw(MeshHandle mesh, const CTransform3D& transform, ShaderHandle shader,
              const ShaderParameters& parameters = {})
    {
        draw(mesh, transform.modelMatrix(), shader, parameters);
    }
    void drawBackground(MeshHandle mesh, const CTransform3D& transform,
                        ShaderHandle shader,
                        const ShaderParameters& parameters = {})
    {
        drawBackground(mesh, transform.modelMatrix(), shader, parameters);
    }
};

} // namespace motor
