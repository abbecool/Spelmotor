#pragma once

namespace motor
{

// Optional 3D rendering access available when Engine uses the OpenGL driver.
class Renderer3D
{
public:
    virtual ~Renderer3D() = default;
    virtual void beginPass() = 0;
    virtual void endPass() = 0;
};

} // namespace motor
