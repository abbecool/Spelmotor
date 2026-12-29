#pragma once

namespace motor
{

// Optional 3D rendering access for backends that expose an OpenGL context.
class Renderer3D
{
public:
    virtual ~Renderer3D() = default;

    // Opens a depth-tested 3D pass. endPass restores the prior GL state so
    // existing 2D drawing can continue in the same frame.
    virtual void beginPass() = 0;
    virtual void endPass() = 0;
};

} // namespace motor
