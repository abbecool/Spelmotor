# M3.12 directional shadow sampling verification

Issue #38 started from Spelmotor `integration/m3`
`ec9453a01e82ba7e2a745e0d5e962fde023a8ab5`, which includes the published
#37 depth target. `Material3D::shadowsEnabled` is independent from
`lightingEnabled` and defaults to false. Lit materials project world positions
through the last completed shadow-pass matrix and compare the resulting depth
with the directional map. Only the direct directional term is occluded;
ambient light, vertex colour, tint, and alpha are preserved. A draw without a
completed depth pass stays unshadowed. Shadow comparisons use a 3 × 3
percentage-closer filter and receiver-angle depth bias, verified separately in
[`shadow-filter-verification.md`](shadow-filter-verification.md).

## TDD and renderer checks

The first focused test build failed because `Material3D` did not yet expose the
shadow preference. The renderer test then passed against the real OpenGL
framebuffer seam. Its synthetic plane receiver is visible to a 24-degree
camera; the raised box caster projects outside the camera view and is submitted
only to the directional depth pass. The test checks that enabling shadows
changes receiver pixels, moving the off-camera box moves the shadow, and
removing the caster removes that change. A triangular ridge also changes the
visible receiver. Shadow-disabled output exactly matches the lit unshadowed
result; a shadow-enabled unlit material exactly matches the unlit result; and
an ambient-only lit receiver is unchanged by the caster.

Release configuration and build used GCC 14.2, CMake 4.5.2, and the existing
task-local SDL prefix under `/workspace/.tidsvik-validation`. Both the 2D and
3D template targets built. Under X11 `:99` with Mesa 25.0.7 software OpenGL 3.3
Core Profile, the renderer-focused CTest passed and the full suite passed all
8/8 tests:

```sh
PYTHONPATH=/workspace/.tidsvik-validation/cmake-pkg \
PATH=/workspace/.tidsvik-validation/cmake-pkg/bin:$PATH \
DISPLAY=:99 LIBGL_ALWAYS_SOFTWARE=1 MESA_GL_VERSION_OVERRIDE=3.3 \
MESA_GLSL_VERSION_OVERRIDE=330 \
MESA_SHADER_CACHE_DIR=/workspace/.tidsvik-validation/mesa-cache \
ctest --test-dir /workspace/.tidsvik-validation/spelmotor38 \
  --output-on-failure
```

The template's real OpenGL smoke ran from `/tmp` and passed. It included the
off-camera box receiver comparison and a second position for the moving box,
along with the existing terrain, lighting, culling, scene-switch and shutdown
checks:

```sh
cd /tmp
DISPLAY=:99 LIBGL_ALWAYS_SOFTWARE=1 MESA_GL_VERSION_OVERRIDE=3.3 \
MESA_GLSL_VERSION_OVERRIDE=330 \
MESA_SHADER_CACHE_DIR=/workspace/.tidsvik-validation/mesa-cache \
/workspace/.tidsvik-validation/spelmotor38/motor_minimal_game_3d \
  --smoke --no-font
```

These are deterministic framebuffer comparisons with Mesa software rendering,
not a hardware-GPU visual check. No Windows/MSYS2 or macOS check was run.
