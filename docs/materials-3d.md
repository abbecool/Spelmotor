# Per-draw 3D materials

`Renderer3D::draw` accepts an optional `Material3D` value alongside a mesh
handle and model transform. Its tint multiplies each vertex colour, including
alpha. A default material uses opaque white, which preserves the mesh's
original colours. Materials are values supplied per draw and own no graphics
resources, so a Game can reuse one uploaded mesh with different tints in the
same pass. The existing two-argument draw remains the default-material path.

Lighting is also opt-in per draw. Set `lightingEnabled` to use ambient and
directional terms with a flat world-space normal calculated from fragment
position derivatives. `lightDirection` points from a surface toward the light;
`ambient` and `directional` are their respective scalar strengths. The default
material leaves lighting disabled, so existing meshes keep their vertex
colours. The lighting multiplier applies to RGB and preserves vertex and tint
alpha.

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

An opt-in lit draw can use the same indexed mesh:

```cpp
motor::Material3D lit;
lit.lightingEnabled = true;
lit.ambient = 0.2f;
lit.directional = 0.8f;
lit.lightDirection = {0.0f, 0.0f, 1.0f};
renderer.draw(mesh, model, lit);
```

`motor_renderer3d_tests` draws one white triangle mesh with default, blue-tint,
then default materials at distinct transforms. It checks captured framebuffer
colours and bounds, then releases the shared mesh. The same test covers 2D
draws queued before 3D and 2D overlays drawn after 3D.

## Optional directional shadows

`Material3D::shadowsEnabled` opts a lit draw into sampling the most recently
completed directional depth pass. It defaults to false and does not change the
default unlit or lighting-only paths. The pass caller submits both receivers
and casters with `beginShadowDepthPass`, `drawShadowDepth`, and
`endShadowDepthPass`, including relevant casters that are outside the camera
view. A shadow suppresses only the direct directional term; ambient light,
vertex colour, tint, and alpha remain. Until the caller completes a depth pass,
shadow-enabled materials render without shadowing. The renderer uses a 3 × 3
percentage-closer comparison and a receiver-angle depth bias. These reduce
aliasing and self-shadowing while preserving direct-light-only attenuation.
Games that draw a custom far-depth sky can use `Renderer3D::drawBackground`;
it keeps depth testing active, disables depth writes for that draw, and
restores the prior depth function and write mask.

The renderer test uses a synthetic plane receiver, an off-camera box caster,
and a triangular ridge. It checks that moving the box moves its visible shadow,
removing the caster restores the receiver, and unlit or shadow-disabled draws
match their no-shadow output. An ambient-only pass stays unchanged by shadowing.

The renderer test also checks that default materials preserve vertex colour,
coplanar indexed triangles receive stable shading, a tilted face receives
reduced directional light, rotating a face changes its world-space lighting,
and reversing the light leaves the ambient term. The checked values use
synthetic geometry and framebuffer readback.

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
display and Mesa environment. For the directional-lighting change, the
renderer-specific test and full suite passed on Mesa 25.0.7-2+deb13u1 with an
OpenGL 3.3 Core Profile context. No Windows verification was performed.

The #35 verification commands were:

```sh
DISPLAY=:99 LIBGL_ALWAYS_SOFTWARE=1 MESA_GL_VERSION_OVERRIDE=3.3 \
  MESA_GLSL_VERSION_OVERRIDE=330 \
  ctest --test-dir /workspace/.tidsvik-validation/spelmotor35 \
  -R '^motor_renderer3d_tests$' --output-on-failure

DISPLAY=:99 LIBGL_ALWAYS_SOFTWARE=1 MESA_GL_VERSION_OVERRIDE=3.3 \
  MESA_GLSL_VERSION_OVERRIDE=330 \
  ctest --test-dir /workspace/.tidsvik-validation/spelmotor35 \
  --output-on-failure
```

Both commands passed; the full suite reported 8/8 tests.
