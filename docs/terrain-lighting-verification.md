# Faceted terrain lighting verification

The 3D template's terrain is generated from a deterministic 1,001 × 1,001
synthetic Heightfield with 1 m spacing and 100 indexed chunks. It colours
vertices from global Heightfield samples, lights each chunk with a flat
world-space face normal, and draws a raised box above the terrain. No game
assets are required.

## Linux checks

Release configuration and full build used the task-local CMake and SDL
dependencies under `/workspace/.tidsvik-validation`:

```sh
PYTHONPATH=/workspace/.tidsvik-validation/cmake-pkg \
PATH=/workspace/.tidsvik-validation/cmake-pkg/bin:$PATH \
PKG_CONFIG_PATH=/workspace/.tidsvik-validation/prefix/lib/pkgconfig \
CPLUS_INCLUDE_PATH=/workspace/.tidsvik-validation/prefix/include \
cmake -S /workspace/spelmotor-36 -B /workspace/.tidsvik-validation/spelmotor36 \
  -DCMAKE_BUILD_TYPE=Release -DMOTOR_BUILD_TESTS=ON \
  -DMOTOR_BUILD_EXAMPLE=ON -DMOTOR_BUILD_EXAMPLE_3D=ON \
  -DCMAKE_PREFIX_PATH=/workspace/.tidsvik-validation/prefix

PYTHONPATH=/workspace/.tidsvik-validation/cmake-pkg \
PATH=/workspace/.tidsvik-validation/cmake-pkg/bin:$PATH \
PKG_CONFIG_PATH=/workspace/.tidsvik-validation/prefix/lib/pkgconfig \
CPLUS_INCLUDE_PATH=/workspace/.tidsvik-validation/prefix/include \
cmake --build /workspace/.tidsvik-validation/spelmotor36 -j2
```

The complete build passed. All 8 CTests passed on Linux, including
`motor_renderer3d_tests`, which checks stable shading across coplanar indexed
faces and directional light response on synthetic triangles:

```sh
DISPLAY=:99 LIBGL_ALWAYS_SOFTWARE=1 MESA_GL_VERSION_OVERRIDE=3.3 \
MESA_GLSL_VERSION_OVERRIDE=330 \
MESA_SHADER_CACHE_DIR=/workspace/.tidsvik-validation/mesa-cache \
ctest --test-dir /workspace/.tidsvik-validation/spelmotor36 --output-on-failure
```

The template smoke check ran from `/tmp` with the Mesa software OpenGL 3.3 Core
context and `--no-font`:

```sh
DISPLAY=:99 LIBGL_ALWAYS_SOFTWARE=1 MESA_GL_VERSION_OVERRIDE=3.3 \
MESA_GLSL_VERSION_OVERRIDE=330 \
MESA_SHADER_CACHE_DIR=/workspace/.tidsvik-validation/mesa-cache \
/workspace/.tidsvik-validation/spelmotor36/motor_minimal_game_3d \
  --smoke --no-font
```

It passed the generated shared-border position/elevation checks, two terrain
load/draw/unload cycles, 100 chunk submissions plus the raised box (2,000,012
triangles), framebuffer pixel changes between two light directions, framebuffer
visibility of the raised box, two frustum-culled views, and two returns to the
playground. Running from `/tmp` with no font confirmed the smoke path starts
and shuts down without external game assets. The HUD font was unavailable and
intentionally disabled for this run.

As a red check, temporarily disabling `Material3D::lightingEnabled` made the
smoke path fail at “Changing terrain light direction did not change visible
pixels.” Restoring lit draws made the same smoke check pass.

No Windows or macOS checks were run for this change. The framebuffer evidence
is from Mesa software rendering on Linux; no manual hardware-GPU visual check
was performed.
