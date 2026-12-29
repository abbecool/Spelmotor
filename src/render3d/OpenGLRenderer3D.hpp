#pragma once

#include <motor/render3d/Renderer3D.hpp>

#include <glad/glad.h>

namespace motor
{

class OpenGLRenderer3D final : public Renderer3D
{
    GLint m_viewport[4]{};
    GLint m_depthFunction = GL_LESS;
    GLboolean m_depthWrite = GL_TRUE;
    GLdouble m_clearDepth = 1.0;
    GLboolean m_depthTest = GL_FALSE;
    GLboolean m_scissorTest = GL_FALSE;
    bool m_passOpen = false;

public:
    void beginPass() override;
    void endPass() override;
};

} // namespace motor
