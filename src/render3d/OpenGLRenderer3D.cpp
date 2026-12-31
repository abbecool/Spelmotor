#include "OpenGLRenderer3D.hpp"
#include "../OpenGLRenderBackend.hpp"
#include "../OpenGLShader.hpp"

#include <SDL3/SDL.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <string>

namespace motor
{
namespace
{
constexpr GLint shadowDepthSize = 4096;
}

OpenGLRenderer3D::OpenGLRenderer3D(OpenGLRenderBackend* backend)
    : m_window(SDL_GL_GetCurrentWindow()), m_context(SDL_GL_GetCurrentContext()),
      m_2dBackend(backend), m_rendererThread(std::this_thread::get_id())
{
    if (!m_window || !m_context)
        throw std::runtime_error("Renderer3D requires a current OpenGL context.");
}

OpenGLRenderer3D::~OpenGLRenderer3D()
{
    if (SDL_GL_GetCurrentContext() != m_context &&
        !SDL_GL_MakeCurrent(m_window, m_context))
        return;
    for (auto& [id, mesh] : m_meshes)
        deleteMesh(mesh);
    for (const auto& [id, program] : m_customPrograms)
        glDeleteProgram(program);
    if (m_program) glDeleteProgram(m_program);
    if (m_shadowDepthTexture) glDeleteTextures(1, &m_shadowDepthTexture);
    if (m_shadowDepthFramebuffer) glDeleteFramebuffers(1, &m_shadowDepthFramebuffer);
    if (m_shadowDepthProgram) glDeleteProgram(m_shadowDepthProgram);
    if (m_shadowPreviewProgram) glDeleteProgram(m_shadowPreviewProgram);
    if (m_shadowPreviewVertexBuffer)
        glDeleteBuffers(1, &m_shadowPreviewVertexBuffer);
    if (m_shadowPreviewVertexArray)
        glDeleteVertexArrays(1, &m_shadowPreviewVertexArray);
}

void OpenGLRenderer3D::ensureRendererContext(const char* operation) const
{
    if (std::this_thread::get_id() != m_rendererThread ||
        SDL_GL_GetCurrentContext() != m_context)
        throw std::logic_error(std::string(operation) +
                               " must run on the renderer thread with its OpenGL context current.");
}

void OpenGLRenderer3D::ensureOutsidePass(const char* operation) const
{
    if (m_passOpen || m_shadowDepthPassOpen)
        throw std::logic_error(std::string(operation) + " must run outside a 3D pass.");
}

void OpenGLRenderer3D::deleteMesh(Mesh& mesh)
{
    if (mesh.indexBuffer) glDeleteBuffers(1, &mesh.indexBuffer);
    if (mesh.vertexBuffer) glDeleteBuffers(1, &mesh.vertexBuffer);
    if (mesh.vertexArray) glDeleteVertexArrays(1, &mesh.vertexArray);
    mesh = {};
}

void OpenGLRenderer3D::ensureProgram()
{
    if (m_program) return;
    constexpr char vertexSource[] = R"(
        #version 330 core
        layout(location = 0) in vec3 aPosition;
        layout(location = 1) in vec4 aColor;
        uniform mat4 uView;
        uniform mat4 uProjection;
        uniform mat4 uModel;
        uniform mat4 uShadowLightViewProjection;
        uniform vec4 uTint;
        out vec3 vWorldPosition;
        out vec4 vShadowPosition;
        out vec4 vColor;
        void main() {
            vec4 worldPosition = uModel * vec4(aPosition, 1.0);
            gl_Position = uProjection * uView * worldPosition;
            vWorldPosition = worldPosition.xyz;
            vShadowPosition = uShadowLightViewProjection * worldPosition;
            vColor = aColor * uTint;
        }
    )";
    constexpr char fragmentSource[] = R"(
        #version 330 core
        in vec4 vColor;
        in vec3 vWorldPosition;
        in vec4 vShadowPosition;
        uniform bool uLightingEnabled;
        uniform bool uShadowsEnabled;
        uniform float uAmbient;
        uniform float uDirectional;
        uniform vec3 uLightDirection;
        uniform sampler2D uShadowDepthTexture;
        out vec4 fragColor;
        void main() {
            vec3 color = vColor.rgb;
            if (uLightingEnabled) {
                vec3 faceNormal = normalize(cross(dFdx(vWorldPosition),
                                                  dFdy(vWorldPosition)));
                vec3 lightDirection = normalize(uLightDirection);
                float diffuse = max(dot(faceNormal, lightDirection), 0.0);
                float visibility = 1.0;
                if (uShadowsEnabled) {
                    vec3 shadow = vShadowPosition.xyz / vShadowPosition.w;
                    shadow = shadow * 0.5 + 0.5;
                    bool insideShadowMap = shadow.x >= 0.0 && shadow.x <= 1.0 &&
                                           shadow.y >= 0.0 && shadow.y <= 1.0 &&
                                           shadow.z >= 0.0 && shadow.z <= 1.0;
                    if (insideShadowMap) {
                        float edgeDistance = min(
                            min(shadow.x, 1.0 - shadow.x),
                            min(shadow.y, 1.0 - shadow.y));
                        float coverageFade = smoothstep(0.0, 0.08,
                                                        edgeDistance);
                        float slopeBias = max(0.0005,
                                              0.0015 * (1.0 - diffuse));
                        vec2 texelSize = 1.0 / vec2(textureSize(
                            uShadowDepthTexture, 0));
                        visibility = 0.0;
                        for (int y = -1; y <= 1; ++y) {
                            for (int x = -1; x <= 1; ++x) {
                                float storedDepth = texture(
                                    uShadowDepthTexture,
                                    shadow.xy + vec2(x, y) * texelSize).r;
                                visibility += shadow.z - slopeBias <= storedDepth
                                    ? 1.0 : 0.0;
                            }
                        }
                        visibility /= 9.0;
                        visibility = mix(1.0, visibility, coverageFade);
                    }
                }
                color *= uAmbient + uDirectional * diffuse * visibility;
            }
            fragColor = vec4(color, vColor.a);
        }
    )";
    m_program = createShaderProgram(vertexSource, fragmentSource);
    m_viewUniform = glGetUniformLocation(m_program, "uView");
    m_projectionUniform = glGetUniformLocation(m_program, "uProjection");
    m_modelUniform = glGetUniformLocation(m_program, "uModel");
    m_tintUniform = glGetUniformLocation(m_program, "uTint");
    m_lightingEnabledUniform = glGetUniformLocation(m_program, "uLightingEnabled");
    m_shadowsEnabledUniform = glGetUniformLocation(m_program, "uShadowsEnabled");
    m_ambientUniform = glGetUniformLocation(m_program, "uAmbient");
    m_directionalUniform = glGetUniformLocation(m_program, "uDirectional");
    m_lightDirectionUniform = glGetUniformLocation(m_program, "uLightDirection");
    m_shadowLightViewProjectionUniform =
        glGetUniformLocation(m_program, "uShadowLightViewProjection");
    m_shadowDepthTextureUniform =
        glGetUniformLocation(m_program, "uShadowDepthTexture");
}

void OpenGLRenderer3D::ensureShadowDepthTarget()
{
    if (m_shadowDepthFramebuffer && m_shadowDepthTexture)
        return;

    GLint previousDrawFramebuffer = 0;
    GLint previousReadFramebuffer = 0;
    GLint previousTexture = 0;
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &previousDrawFramebuffer);
    glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &previousReadFramebuffer);
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &previousTexture);

    glGenTextures(1, &m_shadowDepthTexture);
    glBindTexture(GL_TEXTURE_2D, m_shadowDepthTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24,
                 shadowDepthSize, shadowDepthSize, 0, GL_DEPTH_COMPONENT,
                 GL_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
    constexpr GLfloat borderDepth[] = {1.0f, 1.0f, 1.0f, 1.0f};
    glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, borderDepth);

    glGenFramebuffers(1, &m_shadowDepthFramebuffer);
    glBindFramebuffer(GL_FRAMEBUFFER, m_shadowDepthFramebuffer);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT,
                           GL_TEXTURE_2D, m_shadowDepthTexture, 0);
    glDrawBuffer(GL_NONE);
    glReadBuffer(GL_NONE);
    const GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);

    glBindFramebuffer(GL_DRAW_FRAMEBUFFER,
                      static_cast<GLuint>(previousDrawFramebuffer));
    glBindFramebuffer(GL_READ_FRAMEBUFFER,
                      static_cast<GLuint>(previousReadFramebuffer));
    glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(previousTexture));
    if (status != GL_FRAMEBUFFER_COMPLETE)
    {
        if (m_shadowDepthFramebuffer)
            glDeleteFramebuffers(1, &m_shadowDepthFramebuffer);
        if (m_shadowDepthTexture)
            glDeleteTextures(1, &m_shadowDepthTexture);
        m_shadowDepthFramebuffer = 0;
        m_shadowDepthTexture = 0;
        throw std::runtime_error("Could not create the 4096 by 4096 shadow depth target.");
    }
}

void OpenGLRenderer3D::ensureShadowDepthProgram()
{
    if (m_shadowDepthProgram)
        return;
    constexpr char vertexSource[] = R"(
        #version 330 core
        layout(location = 0) in vec3 aPosition;
        uniform mat4 uLightViewProjection;
        uniform mat4 uModel;
        void main() {
            gl_Position = uLightViewProjection * uModel * vec4(aPosition, 1.0);
        }
    )";
    constexpr char fragmentSource[] = R"(
        #version 330 core
        void main() { }
    )";
    m_shadowDepthProgram = createShaderProgram(vertexSource, fragmentSource);
    m_shadowViewProjectionUniform =
        glGetUniformLocation(m_shadowDepthProgram, "uLightViewProjection");
    m_shadowModelUniform = glGetUniformLocation(m_shadowDepthProgram, "uModel");
}

void OpenGLRenderer3D::ensureShadowPreviewProgram()
{
    if (m_shadowPreviewProgram)
        return;
    constexpr char vertexSource[] = R"(
        #version 330 core
        layout(location = 0) in vec2 aPosition;
        layout(location = 1) in vec2 aUv;
        out vec2 vUv;
        void main() {
            gl_Position = vec4(aPosition, 0.0, 1.0);
            vUv = aUv;
        }
    )";
    constexpr char fragmentSource[] = R"(
        #version 330 core
        in vec2 vUv;
        uniform sampler2D uDepthTexture;
        out vec4 fragColor;
        void main() {
            float depth = texture(uDepthTexture, vUv).r;
            fragColor = vec4(vec3(depth), 1.0);
        }
    )";
    m_shadowPreviewProgram = createShaderProgram(vertexSource, fragmentSource);
    m_shadowPreviewTextureUniform =
        glGetUniformLocation(m_shadowPreviewProgram, "uDepthTexture");
    glGenVertexArrays(1, &m_shadowPreviewVertexArray);
    glGenBuffers(1, &m_shadowPreviewVertexBuffer);
}

OpenGLRenderer3D::Mesh OpenGLRenderer3D::upload(const Geometry3D& geometry)
{
    if (geometry.vertices.empty() || geometry.indices.empty())
        throw std::invalid_argument("3D geometry must contain vertices and indices.");
    GLint previousArray = 0;
    GLint previousBuffer = 0;
    glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &previousArray);
    glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &previousBuffer);
    Mesh mesh;
    mesh.indexCount = static_cast<GLsizei>(geometry.indices.size());
    glGenVertexArrays(1, &mesh.vertexArray);
    glGenBuffers(1, &mesh.vertexBuffer);
    glGenBuffers(1, &mesh.indexBuffer);
    glBindVertexArray(mesh.vertexArray);
    glBindBuffer(GL_ARRAY_BUFFER, mesh.vertexBuffer);
    glBufferData(GL_ARRAY_BUFFER,
                 static_cast<GLsizeiptr>(geometry.vertices.size() * sizeof(Vertex3D)),
                 geometry.vertices.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, mesh.indexBuffer);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER,
                 static_cast<GLsizeiptr>(geometry.indices.size() * sizeof(std::uint32_t)),
                 geometry.indices.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex3D),
                          reinterpret_cast<void*>(offsetof(Vertex3D, position)));
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(Vertex3D),
                          reinterpret_cast<void*>(offsetof(Vertex3D, color)));
    glEnableVertexAttribArray(1);
    glBindVertexArray(static_cast<GLuint>(previousArray));
    glBindBuffer(GL_ARRAY_BUFFER, static_cast<GLuint>(previousBuffer));
    return mesh;
}

MeshHandle OpenGLRenderer3D::createPrimitive(MeshHandle& cache, std::uint32_t id,
                                             Geometry3D (*makeGeometry)())
{
    if (cache.value != 0) return cache;
    ensureRendererContext("3D primitives");
    ensureProgram();
    Mesh uploaded = upload(makeGeometry());
    try
    {
        m_meshes.emplace(id, uploaded);
    }
    catch (...)
    {
        deleteMesh(uploaded);
        throw;
    }
    cache = MeshHandle{id};
    return cache;
}

MeshHandle OpenGLRenderer3D::createBox()
{
    return createPrimitive(m_box, 1, makeBoxGeometry);
}

MeshHandle OpenGLRenderer3D::createPlane()
{
    return createPrimitive(m_plane, 2, makePlaneGeometry);
}

MeshHandle OpenGLRenderer3D::createMesh(const Geometry3D& geometry)
{
    ensureRendererContext("3D meshes");
    ensureOutsidePass("3D meshes");
    if (geometry.vertices.empty())
        throw std::invalid_argument("3D mesh must contain at least one vertex.");
    if (geometry.indices.empty())
        throw std::invalid_argument("3D mesh must contain at least one index.");
    if (geometry.indices.size() % 3 != 0)
        throw std::invalid_argument("3D mesh index count must describe complete triangles.");
    if (geometry.indices.size() > static_cast<std::size_t>(std::numeric_limits<GLsizei>::max()))
        throw std::length_error("3D mesh index count exceeds the OpenGL draw limit.");
    const auto maxBytes = static_cast<std::size_t>(std::numeric_limits<GLsizeiptr>::max());
    if (geometry.vertices.size() > maxBytes / sizeof(Vertex3D))
        throw std::length_error("3D mesh vertex buffer exceeds the OpenGL buffer size limit.");
    if (geometry.indices.size() > maxBytes / sizeof(std::uint32_t))
        throw std::length_error("3D mesh index buffer exceeds the OpenGL buffer size limit.");
    for (std::size_t i = 0; i < geometry.vertices.size(); ++i)
    {
        const auto& position = geometry.vertices[i].position;
        if (!std::isfinite(position.x) || !std::isfinite(position.y) ||
            !std::isfinite(position.z))
            throw std::invalid_argument("3D mesh vertex " + std::to_string(i) +
                                        " has a non-finite position.");
    }
    for (std::size_t i = 0; i < geometry.indices.size(); ++i)
        if (geometry.indices[i] >= geometry.vertices.size())
            throw std::invalid_argument("3D mesh index " + std::to_string(i) +
                                        " references a missing vertex.");
    if (m_nextMeshId == 0)
        throw std::overflow_error("Renderer3D exhausted its custom mesh handle identifiers.");

    ensureProgram();
    const std::uint32_t id = m_nextMeshId;
    Mesh uploaded = upload(geometry);
    try
    {
        m_meshes.emplace(id, uploaded);
    }
    catch (...)
    {
        deleteMesh(uploaded);
        throw;
    }
    m_nextMeshId = id == std::numeric_limits<std::uint32_t>::max() ? 0 : id + 1;
    return MeshHandle{id};
}

void OpenGLRenderer3D::releaseMesh(MeshHandle handle)
{
    ensureRendererContext("3D mesh release");
    ensureOutsidePass("3D mesh release");
    if (handle == m_box || handle == m_plane)
        throw std::invalid_argument("Cached primitive meshes cannot be released.");
    const auto found = m_meshes.find(handle.value);
    if (found == m_meshes.end())
        throw std::invalid_argument("MeshHandle does not refer to a live mesh in this Renderer3D.");
    deleteMesh(found->second);
    m_meshes.erase(found);
}

ShaderHandle OpenGLRenderer3D::createShader(const char* vertexSource,
                                            const char* fragmentSource)
{
    ensureRendererContext("3D shader creation");
    ensureOutsidePass("3D shader creation");
    if (!vertexSource || !fragmentSource)
        throw std::invalid_argument("3D shader sources must not be null.");
    if (m_nextShaderId == 0)
        throw std::overflow_error("Renderer3D exhausted its custom shader identifiers.");

    const GLuint program = createShaderProgram(vertexSource, fragmentSource);
    const std::uint32_t id = m_nextShaderId;
    try
    {
        m_customPrograms.emplace(id, program);
    }
    catch (...)
    {
        glDeleteProgram(program);
        throw;
    }
    m_nextShaderId = id == std::numeric_limits<std::uint32_t>::max() ? 0 : id + 1;
    return ShaderHandle{id};
}

void OpenGLRenderer3D::releaseShader(ShaderHandle handle)
{
    ensureRendererContext("3D shader release");
    ensureOutsidePass("3D shader release");
    const auto found = m_customPrograms.find(handle.value);
    if (found == m_customPrograms.end())
        throw std::invalid_argument("ShaderHandle does not refer to a live shader in this Renderer3D.");
    glDeleteProgram(found->second);
    m_customPrograms.erase(found);
}

void OpenGLRenderer3D::setCamera(const Camera3D& camera)
{
    m_camera = camera;
}

void OpenGLRenderer3D::draw(MeshHandle handle, const Mat4& model)
{
    draw(handle, model, Material3D{});
}

void OpenGLRenderer3D::draw(MeshHandle handle, const Mat4& model,
                            const Material3D& material)
{
    if (!m_passOpen || m_shadowDepthPassOpen)
        throw std::logic_error("3D geometry can only be drawn inside a 3D pass.");
    const auto found = m_meshes.find(handle.value);
    if (found == m_meshes.end())
        throw std::invalid_argument("MeshHandle does not belong to this Renderer3D.");
    int width = 0;
    int height = 0;
    SDL_GetWindowSizeInPixels(m_window, &width, &height);
    if (width <= 0 || height <= 0) return;
    glViewport(0, 0, width, height);
    ensureProgram();
    const Mat4 view = m_camera.viewMatrix();
    const Mat4 projection = m_camera.projectionMatrix(width, height);
    glUseProgram(m_program);
    glUniformMatrix4fv(m_viewUniform, 1, GL_FALSE, view.elements.data());
    glUniformMatrix4fv(m_projectionUniform, 1, GL_FALSE, projection.elements.data());
    glUniformMatrix4fv(m_modelUniform, 1, GL_FALSE, model.elements.data());
    glUniform4f(m_tintUniform, material.tint.r / 255.0f,
                material.tint.g / 255.0f, material.tint.b / 255.0f,
                material.tint.a / 255.0f);
    glUniform1i(m_lightingEnabledUniform, material.lightingEnabled ? GL_TRUE : GL_FALSE);
    const bool shadowsEnabled = material.lightingEnabled &&
                                material.shadowsEnabled &&
                                m_shadowDepthMapValid;
    glUniform1i(m_shadowsEnabledUniform,
                shadowsEnabled ? GL_TRUE : GL_FALSE);
    glUniform1f(m_ambientUniform, material.ambient);
    glUniform1f(m_directionalUniform, material.directional);
    glUniform3f(m_lightDirectionUniform, material.lightDirection.x,
                material.lightDirection.y, material.lightDirection.z);
    glUniformMatrix4fv(m_shadowLightViewProjectionUniform, 1, GL_FALSE,
                       m_shadowLightViewProjection.elements.data());
    glUniform1i(m_shadowDepthTextureUniform, 0);

    GLint previousActiveTexture = GL_TEXTURE0;
    GLint previousShadowDepthTexture = 0;
    if (shadowsEnabled)
    {
        glGetIntegerv(GL_ACTIVE_TEXTURE, &previousActiveTexture);
        glActiveTexture(GL_TEXTURE0);
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &previousShadowDepthTexture);
        glBindTexture(GL_TEXTURE_2D, m_shadowDepthTexture);
    }
    glBindVertexArray(found->second.vertexArray);
    glDrawElements(GL_TRIANGLES, found->second.indexCount, GL_UNSIGNED_INT, nullptr);
    if (shadowsEnabled)
    {
        glBindTexture(GL_TEXTURE_2D,
                      static_cast<GLuint>(previousShadowDepthTexture));
        glActiveTexture(static_cast<GLenum>(previousActiveTexture));
    }
    ++m_stats.drawCalls;
    const auto submitted = static_cast<std::uint64_t>(found->second.indexCount);
    m_stats.submittedIndices += submitted;
    m_stats.triangles += submitted / 3;
}

void OpenGLRenderer3D::draw(MeshHandle handle, const Mat4& model,
                            ShaderHandle shader,
                            const ShaderParameters& parameters)
{
    if (!m_passOpen || m_shadowDepthPassOpen)
        throw std::logic_error("3D geometry can only be drawn inside a 3D pass.");
    const auto mesh = m_meshes.find(handle.value);
    if (mesh == m_meshes.end())
        throw std::invalid_argument("MeshHandle does not belong to this Renderer3D.");
    const auto program = m_customPrograms.find(shader.value);
    if (program == m_customPrograms.end())
        throw std::invalid_argument("ShaderHandle does not refer to a live shader in this Renderer3D.");
    int width = 0;
    int height = 0;
    SDL_GetWindowSizeInPixels(m_window, &width, &height);
    if (width <= 0 || height <= 0) return;
    glViewport(0, 0, width, height);
    const Mat4 view = m_camera.viewMatrix();
    const Mat4 projection = m_camera.projectionMatrix(width, height);
    glUseProgram(program->second);
    const auto setMatrix = [&](const char* name, const Mat4& value) {
        const GLint location = glGetUniformLocation(program->second, name);
        if (location >= 0)
            glUniformMatrix4fv(location, 1, GL_FALSE, value.elements.data());
    };
    setMatrix("uView", view);
    setMatrix("uProjection", projection);
    setMatrix("uModel", model);
    for (const auto& parameter : parameters.entries())
    {
        const GLint location = glGetUniformLocation(program->second,
                                                     parameter.name.c_str());
        if (location < 0) continue;
        std::visit([location](const auto& value) {
            using T = std::decay_t<decltype(value)>;
            if constexpr (std::is_same_v<T, float>) glUniform1f(location, value);
            else if constexpr (std::is_same_v<T, int>) glUniform1i(location, value);
            else if constexpr (std::is_same_v<T, Vec3>)
                glUniform3f(location, value.x, value.y, value.z);
            else glUniformMatrix4fv(location, 1, GL_FALSE, value.elements.data());
        }, parameter.value);
    }
    glBindVertexArray(mesh->second.vertexArray);
    glDrawElements(GL_TRIANGLES, mesh->second.indexCount, GL_UNSIGNED_INT, nullptr);
    ++m_stats.drawCalls;
    const auto submitted = static_cast<std::uint64_t>(mesh->second.indexCount);
    m_stats.submittedIndices += submitted;
    m_stats.triangles += submitted / 3;
}

void OpenGLRenderer3D::drawBackground(MeshHandle handle, const Mat4& model,
                                      ShaderHandle shader,
                                      const ShaderParameters& parameters)
{
    ensureRendererContext("background draw");
    if (!m_passOpen || m_shadowDepthPassOpen)
        throw std::logic_error("3D background can only be drawn inside a 3D pass.");
    GLint previousDepthFunction = GL_LESS;
    GLboolean previousDepthWrite = GL_TRUE;
    glGetIntegerv(GL_DEPTH_FUNC, &previousDepthFunction);
    glGetBooleanv(GL_DEPTH_WRITEMASK, &previousDepthWrite);
    glDepthFunc(GL_LEQUAL);
    glDepthMask(GL_FALSE);
    try
    {
        draw(handle, model, shader, parameters);
    }
    catch (...)
    {
        glDepthFunc(static_cast<GLenum>(previousDepthFunction));
        glDepthMask(previousDepthWrite);
        throw;
    }
    glDepthFunc(static_cast<GLenum>(previousDepthFunction));
    glDepthMask(previousDepthWrite);
}

void OpenGLRenderer3D::beginShadowDepthPass(const Mat4& lightViewProjection)
{
    ensureRendererContext("shadow depth pass");
    ensureOutsidePass("shadow depth pass");
    if (m_shadowDepthPassOpen)
        throw std::logic_error("A shadow depth pass is already open.");

    ensureShadowDepthTarget();
    ensureShadowDepthProgram();
    m_shadowDepthMapValid = false;
    m_shadowLightViewProjection = lightViewProjection;
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING,
                  &m_previousShadowState.drawFramebuffer);
    glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING,
                  &m_previousShadowState.readFramebuffer);
    glGetIntegerv(GL_VIEWPORT, m_previousShadowState.viewport);
    glGetIntegerv(GL_DEPTH_FUNC, &m_previousShadowState.depthFunction);
    glGetIntegerv(GL_CURRENT_PROGRAM, &m_previousShadowState.program);
    glGetIntegerv(GL_VERTEX_ARRAY_BINDING,
                  &m_previousShadowState.vertexArray);
    glGetBooleanv(GL_DEPTH_WRITEMASK, &m_previousShadowState.depthWrite);
    glGetDoublev(GL_DEPTH_CLEAR_VALUE, &m_previousShadowState.clearDepth);
    m_previousShadowState.depthTest = glIsEnabled(GL_DEPTH_TEST);
    m_previousShadowState.scissorTest = glIsEnabled(GL_SCISSOR_TEST);
    m_previousShadowState.cullFace = glIsEnabled(GL_CULL_FACE);

    glBindFramebuffer(GL_FRAMEBUFFER, m_shadowDepthFramebuffer);
    glViewport(0, 0, shadowDepthSize, shadowDepthSize);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glDepthMask(GL_TRUE);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_CULL_FACE);
    glClearDepth(1.0);
    glClear(GL_DEPTH_BUFFER_BIT);
    glUseProgram(m_shadowDepthProgram);
    glUniformMatrix4fv(m_shadowViewProjectionUniform, 1, GL_FALSE,
                       lightViewProjection.elements.data());
    m_shadowDepthPassOpen = true;
}

void OpenGLRenderer3D::drawShadowDepth(MeshHandle handle, const Mat4& model)
{
    ensureRendererContext("shadow depth draw");
    if (!m_shadowDepthPassOpen)
        throw std::logic_error("Shadow depth geometry can only be drawn inside a shadow depth pass.");
    const auto found = m_meshes.find(handle.value);
    if (found == m_meshes.end())
        throw std::invalid_argument("MeshHandle does not belong to this Renderer3D.");
    glUseProgram(m_shadowDepthProgram);
    glUniformMatrix4fv(m_shadowModelUniform, 1, GL_FALSE,
                       model.elements.data());
    glBindVertexArray(found->second.vertexArray);
    glDrawElements(GL_TRIANGLES, found->second.indexCount, GL_UNSIGNED_INT,
                   nullptr);
}

void OpenGLRenderer3D::endShadowDepthPass()
{
    ensureRendererContext("shadow depth pass end");
    if (!m_shadowDepthPassOpen)
        throw std::logic_error("No shadow depth pass is open.");
    if (m_previousShadowState.depthTest)
        glEnable(GL_DEPTH_TEST);
    else
        glDisable(GL_DEPTH_TEST);
    if (m_previousShadowState.scissorTest)
        glEnable(GL_SCISSOR_TEST);
    else
        glDisable(GL_SCISSOR_TEST);
    if (m_previousShadowState.cullFace)
        glEnable(GL_CULL_FACE);
    else
        glDisable(GL_CULL_FACE);
    glDepthFunc(static_cast<GLenum>(m_previousShadowState.depthFunction));
    glDepthMask(m_previousShadowState.depthWrite);
    glClearDepth(m_previousShadowState.clearDepth);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER,
                      static_cast<GLuint>(m_previousShadowState.drawFramebuffer));
    glBindFramebuffer(GL_READ_FRAMEBUFFER,
                      static_cast<GLuint>(m_previousShadowState.readFramebuffer));
    glViewport(m_previousShadowState.viewport[0],
               m_previousShadowState.viewport[1],
               m_previousShadowState.viewport[2],
               m_previousShadowState.viewport[3]);
    glBindVertexArray(static_cast<GLuint>(m_previousShadowState.vertexArray));
    glUseProgram(static_cast<GLuint>(m_previousShadowState.program));
    m_shadowDepthPassOpen = false;
    m_shadowDepthMapValid = true;
}

void OpenGLRenderer3D::drawShadowDepthPreview(int x, int y, int width,
                                              int height)
{
    ensureRendererContext("shadow depth preview");
    if (!m_passOpen)
        throw std::logic_error("Shadow depth preview can only be drawn inside a 3D pass.");
    if (m_shadowDepthPassOpen || !m_shadowDepthTexture)
        throw std::logic_error("Shadow depth preview requires a completed shadow depth pass.");
    GLint viewport[4]{};
    glGetIntegerv(GL_VIEWPORT, viewport);
    if (x < 0 || y < 0 || width <= 0 || height <= 0 ||
        x > viewport[2] - width || y > viewport[3] - height)
        throw std::out_of_range("Shadow depth preview must fit inside the current viewport.");
    ensureShadowPreviewProgram();

    const float left = -1.0f + 2.0f * static_cast<float>(x) /
                                   static_cast<float>(viewport[2]);
    const float right = -1.0f + 2.0f * static_cast<float>(x + width) /
                                    static_cast<float>(viewport[2]);
    const float bottom = -1.0f + 2.0f * static_cast<float>(y) /
                                     static_cast<float>(viewport[3]);
    const float top = -1.0f + 2.0f * static_cast<float>(y + height) /
                                  static_cast<float>(viewport[3]);
    constexpr float textureMin = 0.0f;
    constexpr float textureMax = 1.0f;
    const float vertices[] = {
        left, bottom, textureMin, textureMin,
        right, bottom, textureMax, textureMin,
        right, top, textureMax, textureMax,
        left, bottom, textureMin, textureMin,
        right, top, textureMax, textureMax,
        left, top, textureMin, textureMax};

    GLint previousArrayBuffer = 0;
    GLint previousVertexArray = 0;
    GLint previousProgram = 0;
    GLint previousActiveTexture = 0;
    GLint previousTexture = 0;
    GLboolean previousDepthWrite = GL_TRUE;
    const GLboolean previousDepthTest = glIsEnabled(GL_DEPTH_TEST);
    const GLboolean previousBlend = glIsEnabled(GL_BLEND);
    const GLboolean previousCullFace = glIsEnabled(GL_CULL_FACE);
    glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &previousArrayBuffer);
    glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &previousVertexArray);
    glGetIntegerv(GL_CURRENT_PROGRAM, &previousProgram);
    glGetIntegerv(GL_ACTIVE_TEXTURE, &previousActiveTexture);
    glGetBooleanv(GL_DEPTH_WRITEMASK, &previousDepthWrite);

    glActiveTexture(GL_TEXTURE0);
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &previousTexture);
    glUseProgram(m_shadowPreviewProgram);
    glUniform1i(m_shadowPreviewTextureUniform, 0);
    glBindTexture(GL_TEXTURE_2D, m_shadowDepthTexture);
    glBindVertexArray(m_shadowPreviewVertexArray);
    glBindBuffer(GL_ARRAY_BUFFER, m_shadowPreviewVertexBuffer);
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STREAM_DRAW);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), nullptr);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float),
                          reinterpret_cast<void*>(2 * sizeof(float)));
    glEnableVertexAttribArray(1);
    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);
    glDrawArrays(GL_TRIANGLES, 0, 6);

    if (previousDepthTest)
        glEnable(GL_DEPTH_TEST);
    else
        glDisable(GL_DEPTH_TEST);
    if (previousBlend)
        glEnable(GL_BLEND);
    else
        glDisable(GL_BLEND);
    if (previousCullFace)
        glEnable(GL_CULL_FACE);
    else
        glDisable(GL_CULL_FACE);
    glDepthMask(previousDepthWrite);
    glBindVertexArray(static_cast<GLuint>(previousVertexArray));
    glBindBuffer(GL_ARRAY_BUFFER, static_cast<GLuint>(previousArrayBuffer));
    glUseProgram(static_cast<GLuint>(previousProgram));
    glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(previousTexture));
    glActiveTexture(static_cast<GLenum>(previousActiveTexture));
}

std::pair<int, int> OpenGLRenderer3D::shadowDepthTargetSize() const
{
    return {shadowDepthSize, shadowDepthSize};
}

void OpenGLRenderer3D::beginPass()
{
    if (m_passOpen || m_shadowDepthPassOpen)
        throw std::logic_error("An OpenGL 3D pass is already open.");

    if (m_2dBackend)
        m_2dBackend->flushPending2D();
    glGetIntegerv(GL_VIEWPORT, m_previousState.viewport);
    glGetIntegerv(GL_DEPTH_FUNC, &m_previousState.depthFunction);
    glGetBooleanv(GL_DEPTH_WRITEMASK, &m_previousState.depthWrite);
    glGetDoublev(GL_DEPTH_CLEAR_VALUE, &m_previousState.clearDepth);
    glGetIntegerv(GL_CURRENT_PROGRAM, &m_previousState.program);
    glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &m_previousState.vertexArray);
    m_previousState.depthTest = glIsEnabled(GL_DEPTH_TEST);
    m_previousState.scissorTest = glIsEnabled(GL_SCISSOR_TEST);
    m_previousState.cullFace = glIsEnabled(GL_CULL_FACE);

    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glDepthMask(GL_TRUE);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_CULL_FACE);
    glClearDepth(1.0);
    if (m_depthClearPending)
    {
        glClear(GL_DEPTH_BUFFER_BIT);
        m_depthClearPending = false;
    }
    m_passOpen = true;
}

void OpenGLRenderer3D::endPass()
{
    if (!m_passOpen)
        throw std::logic_error("No OpenGL 3D pass is open.");

    if (m_previousState.depthTest)
        glEnable(GL_DEPTH_TEST);
    else
        glDisable(GL_DEPTH_TEST);
    if (m_previousState.scissorTest)
        glEnable(GL_SCISSOR_TEST);
    else
        glDisable(GL_SCISSOR_TEST);
    if (m_previousState.cullFace)
        glEnable(GL_CULL_FACE);
    else
        glDisable(GL_CULL_FACE);
    glDepthFunc(static_cast<GLenum>(m_previousState.depthFunction));
    glDepthMask(m_previousState.depthWrite);
    glClearDepth(m_previousState.clearDepth);
    glViewport(m_previousState.viewport[0], m_previousState.viewport[1],
               m_previousState.viewport[2], m_previousState.viewport[3]);
    glBindVertexArray(static_cast<GLuint>(m_previousState.vertexArray));
    glUseProgram(static_cast<GLuint>(m_previousState.program));
    m_passOpen = false;
}

void OpenGLRenderer3D::beginFrame()
{
    m_depthClearPending = true;
    m_stats = {};
}

} // namespace motor
