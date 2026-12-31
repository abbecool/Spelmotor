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
    if (m_passOpen)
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
        uniform vec4 uTint;
        out vec3 vWorldPosition;
        out vec4 vColor;
        void main() {
            vec4 worldPosition = uModel * vec4(aPosition, 1.0);
            gl_Position = uProjection * uView * worldPosition;
            vWorldPosition = worldPosition.xyz;
            vColor = aColor * uTint;
        }
    )";
    constexpr char fragmentSource[] = R"(
        #version 330 core
        in vec4 vColor;
        in vec3 vWorldPosition;
        uniform bool uLightingEnabled;
        uniform float uAmbient;
        uniform float uDirectional;
        uniform vec3 uLightDirection;
        out vec4 fragColor;
        void main() {
            vec3 color = vColor.rgb;
            if (uLightingEnabled) {
                vec3 faceNormal = normalize(cross(dFdx(vWorldPosition),
                                                  dFdy(vWorldPosition)));
                float diffuse = max(dot(faceNormal, normalize(uLightDirection)), 0.0);
                color *= uAmbient + uDirectional * diffuse;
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
    m_ambientUniform = glGetUniformLocation(m_program, "uAmbient");
    m_directionalUniform = glGetUniformLocation(m_program, "uDirectional");
    m_lightDirectionUniform = glGetUniformLocation(m_program, "uLightDirection");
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
    if (!m_passOpen)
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
    glUniform1f(m_ambientUniform, material.ambient);
    glUniform1f(m_directionalUniform, material.directional);
    glUniform3f(m_lightDirectionUniform, material.lightDirection.x,
                material.lightDirection.y, material.lightDirection.z);
    glBindVertexArray(found->second.vertexArray);
    glDrawElements(GL_TRIANGLES, found->second.indexCount, GL_UNSIGNED_INT, nullptr);
    ++m_stats.drawCalls;
    const auto submitted = static_cast<std::uint64_t>(found->second.indexCount);
    m_stats.submittedIndices += submitted;
    m_stats.triangles += submitted / 3;
}

void OpenGLRenderer3D::beginPass()
{
    if (m_passOpen)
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
