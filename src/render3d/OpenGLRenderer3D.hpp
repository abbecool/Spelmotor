#pragma once

#include <motor/render3d/Renderer3D.hpp>
#include <motor/render3d/Geometry3D.hpp>

#include <glad/glad.h>
#include <SDL3/SDL_video.h>

#include <unordered_map>

namespace motor
{

class OpenGLRenderer3D final : public Renderer3D
{
    struct Mesh
    {
        GLuint vertexArray = 0;
        GLuint vertexBuffer = 0;
        GLuint indexBuffer = 0;
        GLsizei indexCount = 0;
    };

    SDL_Window* m_window = nullptr;
    SDL_GLContext m_context = nullptr;
    GLint m_viewport[4]{};
    GLint m_depthFunction = GL_LESS;
    GLboolean m_depthWrite = GL_TRUE;
    GLdouble m_clearDepth = 1.0;
    GLboolean m_depthTest = GL_FALSE;
    GLboolean m_scissorTest = GL_FALSE;
    GLboolean m_cullFace = GL_FALSE;
    GLint m_previousProgram = 0;
    GLint m_previousVertexArray = 0;
    bool m_passOpen = false;
    GLuint m_program = 0;
    GLint m_viewUniform = -1;
    GLint m_projectionUniform = -1;
    GLint m_modelUniform = -1;
    MeshHandle m_box{};
    MeshHandle m_plane{};
    std::unordered_map<std::uint32_t, Mesh> m_meshes;

    void ensureProgram();
    Mesh upload(const Geometry3D& geometry);
    MeshHandle createPrimitive(MeshHandle& cache, std::uint32_t id,
                               Geometry3D (*makeGeometry)());

public:
    OpenGLRenderer3D();
    ~OpenGLRenderer3D() override;
    void beginPass() override;
    void endPass() override;
    MeshHandle createBox() override;
    MeshHandle createPlane() override;
    void setCamera(const Camera3D& camera) override;
    void draw(MeshHandle mesh, const Mat4& model) override;

private:
    Camera3D m_camera;
};

} // namespace motor
