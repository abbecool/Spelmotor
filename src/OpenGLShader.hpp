#pragma once

#include <glad/glad.h>

#include <stdexcept>
#include <string>

namespace motor
{
inline unsigned int compileShader(unsigned int type, const char* source)
{
    unsigned int shader = glCreateShader(type);
    if (!shader)
    {
        throw std::runtime_error("OpenGL shader creation failed");
    }
    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);

    int success = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
    if (success)
    {
        return shader;
    }

    char infoLog[512] = {};
    glGetShaderInfoLog(shader, sizeof(infoLog), nullptr, infoLog);
    glDeleteShader(shader);
    throw std::runtime_error(std::string("OpenGL shader compile failed: ") +
                             infoLog);
}

inline unsigned int createShaderProgram(const char* vertexSource,
                                        const char* fragmentSource)
{
    struct Shader
    {
        unsigned int id;
        ~Shader() { glDeleteShader(id); }
    };
    const Shader vertex{compileShader(GL_VERTEX_SHADER, vertexSource)};
    const Shader fragment{compileShader(GL_FRAGMENT_SHADER, fragmentSource)};

    unsigned int program = glCreateProgram();
    if (!program)
    {
        throw std::runtime_error("OpenGL program creation failed");
    }
    glAttachShader(program, vertex.id);
    glAttachShader(program, fragment.id);
    glLinkProgram(program);

    int success = 0;
    glGetProgramiv(program, GL_LINK_STATUS, &success);
    if (success)
    {
        return program;
    }

    char infoLog[512] = {};
    glGetProgramInfoLog(program, sizeof(infoLog), nullptr, infoLog);
    glDeleteProgram(program);
    throw std::runtime_error(std::string("OpenGL shader link failed: ") +
                             infoLog);
}
} // namespace motor
