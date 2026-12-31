# Per-draw 3D materials

`Renderer3D::draw` accepts an optional `Material3D` value alongside a mesh
handle and model transform. Its tint multiplies each vertex colour, including
alpha. A default material uses opaque white, which preserves the mesh's
original colours. Materials are values supplied per draw and own no graphics
resources, so a Game can reuse one uploaded mesh with different tints in the
same pass. The existing two-argument draw remains the default-material path.

```cpp
const motor::MeshHandle mesh = renderer.createMesh(geometry);
const motor::Material3D blue{{30, 90, 230, 255}};

renderer.beginPass();
renderer.draw(mesh, leftTransform); // Original vertex colours
renderer.draw(mesh, rightTransform, blue);
renderer.draw(mesh, anotherTransform); // Default colours restored
renderer.endPass();
renderer.releaseMesh(mesh);
```

`motor_renderer3d_tests` draws one white triangle mesh with default, blue-tint,
then default materials at distinct transforms. It checks captured framebuffer
colours and bounds, then releases the shared mesh. The same test covers 2D
draws queued before 3D and 2D overlays drawn after 3D.

Linux headless verification used the workspace's existing Xorg `:99` display,
Mesa software rendering and `MESA_GL_VERSION_OVERRIDE=3.3`:

```sh
DISPLAY=:99 LIBGL_ALWAYS_SOFTWARE=1 MESA_GL_VERSION_OVERRIDE=3.3 \
  ctest --test-dir /workspace/.tidsvik-validation/spelmotor34-make \
  -R '^motor_renderer3d_tests$' --output-on-failure
```

This verifies the OpenGL 3.3 shader path under Mesa software rendering. No
Windows run was performed for this change. In this implementation session, the
full build completed and CTest passed all 8 registered tests with the same
display and Mesa environment.
