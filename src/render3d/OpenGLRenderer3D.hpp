#pragma once

#include <motor/render3d/Renderer3D.hpp>
#include <motor/render3d/Geometry3D.hpp>

#include <glad/glad.h>
#include <SDL3/SDL_video.h>

#include <unordered_map>
#include <thread>

namespace motor
{

class OpenGLRenderBackend;

class OpenGLRenderer3D final : public Renderer3D
{
    struct PassState
    {
        GLint viewport[4]{};
        GLint depthFunction = GL_LESS;
        GLboolean depthWrite = GL_TRUE;
        GLdouble clearDepth = 1.0;
        GLboolean depthTest = GL_FALSE;
        GLboolean scissorTest = GL_FALSE;
        GLboolean cullFace = GL_FALSE;
        GLint program = 0;
        GLint vertexArray = 0;
    };

    struct Mesh
    {
        GLuint vertexArray = 0;
        GLuint vertexBuffer = 0;
        GLuint indexBuffer = 0;
        GLsizei indexCount = 0;
    };

    struct ShadowPassState
    {
        GLint drawFramebuffer = 0;
        GLint readFramebuffer = 0;
        GLint viewport[4]{};
        GLint depthFunction = GL_LESS;
        GLint program = 0;
        GLint vertexArray = 0;
        GLboolean depthWrite = GL_TRUE;
        GLdouble clearDepth = 1.0;
        GLboolean depthTest = GL_FALSE;
        GLboolean scissorTest = GL_FALSE;
        GLboolean cullFace = GL_FALSE;
    };

    SDL_Window* m_window = nullptr;
    SDL_GLContext m_context = nullptr;
    OpenGLRenderBackend* m_2dBackend = nullptr;
    PassState m_previousState;
    bool m_passOpen = false;
    bool m_shadowDepthPassOpen = false;
    bool m_shadowDepthMapValid = false;
    bool m_depthClearPending = true;
    RenderStats3D m_stats;
    GLuint m_program = 0;
    GLuint m_shadowDepthFramebuffer = 0;
    GLuint m_shadowDepthTexture = 0;
    GLuint m_shadowDepthProgram = 0;
    GLuint m_shadowPreviewProgram = 0;
    GLuint m_shadowPreviewVertexArray = 0;
    GLuint m_shadowPreviewVertexBuffer = 0;
    GLint m_shadowViewProjectionUniform = -1;
    GLint m_shadowModelUniform = -1;
    GLint m_shadowPreviewTextureUniform = -1;
    ShadowPassState m_previousShadowState;
    GLint m_viewUniform = -1;
    GLint m_projectionUniform = -1;
    GLint m_modelUniform = -1;
    GLint m_tintUniform = -1;
    GLint m_lightingEnabledUniform = -1;
    GLint m_shadowsEnabledUniform = -1;
    GLint m_ambientUniform = -1;
    GLint m_directionalUniform = -1;
    GLint m_lightDirectionUniform = -1;
    GLint m_shadowLightViewProjectionUniform = -1;
    GLint m_shadowDepthTextureUniform = -1;
    Mat4 m_shadowLightViewProjection = Mat4::identity();
    MeshHandle m_box{};
    MeshHandle m_plane{};
    std::unordered_map<std::uint32_t, Mesh> m_meshes;
    std::uint32_t m_nextMeshId = 3;
    std::unordered_map<std::uint32_t, GLuint> m_customPrograms;
    std::uint32_t m_nextShaderId = 1;
    std::thread::id m_rendererThread;

    void ensureProgram();
    void ensureShadowDepthTarget();
    void ensureShadowDepthProgram();
    void ensureShadowPreviewProgram();
    void ensureRendererContext(const char* operation) const;
    void ensureOutsidePass(const char* operation) const;
    static void deleteMesh(Mesh& mesh);
    Mesh upload(const Geometry3D& geometry);
    MeshHandle createPrimitive(MeshHandle& cache, std::uint32_t id,
                               Geometry3D (*makeGeometry)());

public:
    explicit OpenGLRenderer3D(OpenGLRenderBackend* backend);
    ~OpenGLRenderer3D() override;
    void beginPass() override;
    void endPass() override;
    void beginFrame();
    MeshHandle createBox() override;
    MeshHandle createPlane() override;
    MeshHandle createMesh(const Geometry3D& geometry) override;
    void releaseMesh(MeshHandle mesh) override;
    ShaderHandle createShader(const char* vertexSource,
                              const char* fragmentSource) override;
    void releaseShader(ShaderHandle shader) override;
    void setCamera(const Camera3D& camera) override;
    void draw(MeshHandle mesh, const Mat4& model) override;
    void draw(MeshHandle mesh, const Mat4& model,
              const Material3D& material) override;
    void draw(MeshHandle mesh, const Mat4& model, ShaderHandle shader,
              const ShaderParameters& parameters = {}) override;
    void drawBackground(MeshHandle mesh, const Mat4& model, ShaderHandle shader,
                        const ShaderParameters& parameters = {}) override;
    void beginShadowDepthPass(const Mat4& lightViewProjection) override;
    void drawShadowDepth(MeshHandle mesh, const Mat4& model) override;
    void endShadowDepthPass() override;
    void drawShadowDepthPreview(int x, int y, int width, int height) override;
    std::pair<int, int> shadowDepthTargetSize() const override;
    RenderStats3D stats() const override { return m_stats; }

private:
    Camera3D m_camera;
};

} // namespace motor
