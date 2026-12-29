#include "OpenGLRenderer3D.hpp"

#include <stdexcept>

namespace motor
{

void OpenGLRenderer3D::beginPass()
{
    if (m_passOpen)
        throw std::logic_error("An OpenGL 3D pass is already open.");

    glGetIntegerv(GL_VIEWPORT, m_viewport);
    glGetIntegerv(GL_DEPTH_FUNC, &m_depthFunction);
    glGetBooleanv(GL_DEPTH_WRITEMASK, &m_depthWrite);
    glGetDoublev(GL_DEPTH_CLEAR_VALUE, &m_clearDepth);
    m_depthTest = glIsEnabled(GL_DEPTH_TEST);
    m_scissorTest = glIsEnabled(GL_SCISSOR_TEST);

    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glDepthMask(GL_TRUE);
    glDisable(GL_SCISSOR_TEST);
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
    glDepthFunc(static_cast<GLenum>(m_depthFunction));
    glDepthMask(m_depthWrite);
    glClearDepth(m_clearDepth);
    // The pass leaves the drawable viewport untouched. Reapply the captured
    // value in case the caller changed it while the pass was open.
    glViewport(m_viewport[0], m_viewport[1], m_viewport[2], m_viewport[3]);
    m_passOpen = false;
}

} // namespace motor
