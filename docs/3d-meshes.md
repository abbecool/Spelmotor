# Custom 3D meshes

Games can provide colored indexed triangles to `Renderer3D::createMesh`. The
call uploads the geometry synchronously and returns a renderer-owned
`MeshHandle`. Keep the handle to share one uploaded mesh across entities or
draw calls; the `Geometry3D` arrays can be cleared or discarded as soon as the
call returns.

```cpp
motor::Geometry3D geometry{
    {{{-1.0f, 0.0f, 0.0f}, {220, 80, 60, 255}},
     {{1.0f, 0.0f, 0.0f}, {60, 180, 90, 255}},
     {{0.0f, 1.0f, 0.0f}, {70, 100, 220, 255}}},
    {0, 1, 2}};

// Create and release meshes on the renderer thread, outside a 3D pass.
const motor::MeshHandle triangle = renderer.createMesh(geometry);
geometry.vertices.clear();
geometry.indices.clear();

renderer.beginPass();
renderer.draw(triangle, motor::Mat4::translation({0.0f, 0.0f, -3.0f}));
renderer.endPass();

renderer.releaseMesh(triangle); // Optional; shutdown releases remaining meshes.
```

Geometry must contain vertices and indices, complete triangles, in-range
indices, and finite vertex positions. The index type is `std::uint32_t`, so
indices above 65535 are supported. Invalid geometry throws a descriptive
exception before upload. Handles belong to their renderer; released handles
become invalid and identifiers are not reused during that renderer's lifetime.
The built-in box and plane meshes are cached and cannot be released.

## Repeatable OpenGL smoke check

Configure with the repository's Windows MSYS2 UCRT64 toolchain, build the
renderer test, then run it:

```powershell
$env:PATH = 'C:\msys64\ucrt64\bin;' + $env:PATH
cmake -S . -B build/t23 -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build/t23 --target motor_renderer3d_tests
ctest --test-dir build/t23 -R motor_renderer3d_tests --output-on-failure
```

The test captures the framebuffer after drawing a custom triangle whose
indices refer to vertices 65534 through 65536, clears the CPU arrays, and
checks the captured color. It also draws the same handle at two transforms,
checks depth-tested rendering, rejects malformed geometry and stale handles,
and checks pass and renderer-thread restrictions.
