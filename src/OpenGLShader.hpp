#pragma once

#include <glad/glad.h>

#include <cstddef>
#include <stdexcept>
#include <string>

namespace motor
{
template <typename GetObjectiv, typename GetInfoLog>
inline std::string getObjectInfoLog(unsigned int object, unsigned int lengthQuery,
                                    GetObjectiv getObjectiv,
                                    GetInfoLog getInfoLog)
{
    int length = 0;
    getObjectiv(object, lengthQuery, &length);
    std::string log(static_cast<std::size_t>(length > 1 ? length : 1), '\0');
    getInfoLog(object, static_cast<int>(log.size()), nullptr, log.data());
    return log;
}

inline unsigned int compileShader(unsigned int type, const char* source,
                                  const char* stage)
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

    const std::string infoLog = getObjectInfoLog(
        shader, GL_INFO_LOG_LENGTH, glGetShaderiv, glGetShaderInfoLog);
    glDeleteShader(shader);
    throw std::runtime_error(std::string("OpenGL ") + stage +
                             " shader compile failed: " +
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
    struct Program
    {
        unsigned int id;
        ~Program()
        {
            if (id)
            {
                glDeleteProgram(id);
            }
        }
    };
    const Shader vertex{compileShader(GL_VERTEX_SHADER, vertexSource, "vertex")};
    const Shader fragment{compileShader(GL_FRAGMENT_SHADER, fragmentSource, "fragment")};

    Program program{glCreateProgram()};
    if (!program.id)
    {
        throw std::runtime_error("OpenGL program creation failed");
    }
    glAttachShader(program.id, vertex.id);
    glAttachShader(program.id, fragment.id);
    glLinkProgram(program.id);

    int success = 0;
    glGetProgramiv(program.id, GL_LINK_STATUS, &success);
    if (success)
    {
        const unsigned int result = program.id;
        program.id = 0;
        return result;
    }

    const std::string infoLog = getObjectInfoLog(
        program.id, GL_INFO_LOG_LENGTH, glGetProgramiv, glGetProgramInfoLog);
    throw std::runtime_error(std::string("OpenGL program link failed: ") +
                             infoLog);
}
} // namespace motor
