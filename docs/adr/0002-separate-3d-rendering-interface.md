# Expose 3D rendering through a separate interface

SDL Renderer remains the default for existing 2D Games and has no 3D support. Give Games a separate, backend-independent 3D interface implemented by the existing OpenGL 3.3 Core backend so 2D backends need no 3D stubs. Both interfaces share the window, graphics context and frame lifecycle so a Game can draw a 2D overlay over a depth-tested world.
