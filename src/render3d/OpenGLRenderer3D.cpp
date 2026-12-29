#include "OpenGLRenderer3D.hpp"

#include <SDL3/SDL.h>

#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>

namespace motor
{
namespace
{
template <typename GetObjectiv, typename GetInfoLog>
std::string getObjectInfoLog(GLuint object, GLenum lengthQuery,
                             GetObjectiv getObjectiv, GetInfoLog getInfoLog)
{
    GLint length = 0;
    getObjectiv(object, lengthQuery, &length);
    std::string log(static_cast<std::size_t>(length > 1 ? length : 1), '\0');
    getInfoLog(object, length, nullptr, log.data());
    return log;
}

GLuint compileShader(GLenum type, const char* source)
{
    const GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);
    GLint success = GL_FALSE;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
    if (success == GL_FALSE)
    {
        const std::string log = getObjectInfoLog(shader, GL_INFO_LOG_LENGTH,
                                                 glGetShaderiv, glGetShaderInfoLog);
        glDeleteShader(shader);
        throw std::runtime_error("Renderer3D shader compilation failed: " + log);
    }
    return shader;
}
} // namespace

OpenGLRenderer3D::OpenGLRenderer3D()
    : m_window(SDL_GL_GetCurrentWindow()), m_context(SDL_GL_GetCurrentContext())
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
    {
        if (mesh.indexBuffer) glDeleteBuffers(1, &mesh.indexBuffer);
        if (mesh.vertexBuffer) glDeleteBuffers(1, &mesh.vertexBuffer);
        if (mesh.vertexArray) glDeleteVertexArrays(1, &mesh.vertexArray);
    }
    if (m_program) glDeleteProgram(m_program);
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
        out vec4 vColor;
        void main() {
            gl_Position = uProjection * uView * uModel * vec4(aPosition, 1.0);
            vColor = aColor;
        }
    )";
    constexpr char fragmentSource[] = R"(
        #version 330 core
        in vec4 vColor;
        out vec4 fragColor;
        void main() { fragColor = vColor; }
    )";
    const GLuint vertex = compileShader(GL_VERTEX_SHADER, vertexSource);
    GLuint fragment = 0;
    try
    {
        fragment = compileShader(GL_FRAGMENT_SHADER, fragmentSource);
        m_program = glCreateProgram();
        glAttachShader(m_program, vertex);
        glAttachShader(m_program, fragment);
        glLinkProgram(m_program);
        GLint success = GL_FALSE;
        glGetProgramiv(m_program, GL_LINK_STATUS, &success);
        if (success == GL_FALSE)
        {
            const std::string log = getObjectInfoLog(m_program, GL_INFO_LOG_LENGTH,
                                                     glGetProgramiv, glGetProgramInfoLog);
            glDeleteProgram(m_program);
            m_program = 0;
            throw std::runtime_error("Renderer3D shader link failed: " + log);
        }
        m_viewUniform = glGetUniformLocation(m_program, "uView");
        m_projectionUniform = glGetUniformLocation(m_program, "uProjection");
        m_modelUniform = glGetUniformLocation(m_program, "uModel");
    }
    catch (...)
    {
        glDeleteShader(vertex);
        if (fragment) glDeleteShader(fragment);
        throw;
    }
    glDeleteShader(vertex);
    glDeleteShader(fragment);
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
    ensureProgram();
    m_meshes.emplace(id, upload(makeGeometry()));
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

void OpenGLRenderer3D::setCamera(const Camera3D& camera)
{
    m_camera = camera;
}

void OpenGLRenderer3D::draw(MeshHandle handle, const Mat4& model)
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
    glBindVertexArray(found->second.vertexArray);
    glDrawElements(GL_TRIANGLES, found->second.indexCount, GL_UNSIGNED_INT, nullptr);
}

void OpenGLRenderer3D::beginPass()
{
    if (m_passOpen)
        throw std::logic_error("An OpenGL 3D pass is already open.");

    glGetIntegerv(GL_VIEWPORT, m_viewport);
    glGetIntegerv(GL_DEPTH_FUNC, &m_depthFunction);
    glGetBooleanv(GL_DEPTH_WRITEMASK, &m_depthWrite);
    glGetDoublev(GL_DEPTH_CLEAR_VALUE, &m_clearDepth);
    glGetIntegerv(GL_CURRENT_PROGRAM, &m_previousProgram);
    glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &m_previousVertexArray);
    m_depthTest = glIsEnabled(GL_DEPTH_TEST);
    m_scissorTest = glIsEnabled(GL_SCISSOR_TEST);
    m_cullFace = glIsEnabled(GL_CULL_FACE);

    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glDepthMask(GL_TRUE);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_CULL_FACE);
    glClearDepth(1.0);
    glClear(GL_DEPTH_BUFFER_BIT);
    m_passOpen = true;
}

void OpenGLRenderer3D::endPass()
{
    if (!m_passOpen)
        throw std::logic_error("No OpenGL 3D pass is open.");

    if (m_depthTest)
        glEnable(GL_DEPTH_TEST);
    else
        glDisable(GL_DEPTH_TEST);
    if (m_scissorTest)
        glEnable(GL_SCISSOR_TEST);
    else
        glDisable(GL_SCISSOR_TEST);
    if (m_cullFace)
        glEnable(GL_CULL_FACE);
    else
        glDisable(GL_CULL_FACE);
    glDepthFunc(static_cast<GLenum>(m_depthFunction));
    glDepthMask(m_depthWrite);
    glClearDepth(m_clearDepth);
    glViewport(m_viewport[0], m_viewport[1], m_viewport[2], m_viewport[3]);
    glBindVertexArray(static_cast<GLuint>(m_previousVertexArray));
    glUseProgram(static_cast<GLuint>(m_previousProgram));
    m_passOpen = false;
}

} // namespace motor
