# M3.11 directional shadow-depth verification

Issue #37 started from Spelmotor `integration/m3`
`f120cb05526617004be58ec987210bba74d566d3`. The feature adds an optional
4096 × 4096 OpenGL depth target, a depth-only caster pass, and a bounded
screen-space grayscale preview. The 3D template uses a synthetic receiver
plane and raised box; press P to toggle a 160 × 160 pixel preview. Default
materials, normal 2D rendering, and the existing unlit pipeline are unchanged.

## TDD and automated checks

The first focused build failed at the new public test seam because
`Renderer3D` had no shadow depth API. After adding the depth target and pass,
the renderer test verified the fixed target dimensions, distinct sampled depth
for the box top and receiver patches, framebuffer changes when the light
matrix changes, preview bounds, and restoration of the framebuffer and
viewport before normal drawing.

The Release build used GCC 14.2, CMake 4.5.2, and the task-local SDL prefix in
`/workspace/.tidsvik-validation`:

```sh
PYTHONPATH=/workspace/.tidsvik-validation/cmake-pkg \
PATH=/workspace/.tidsvik-validation/cmake-pkg/bin:$PATH \
PKG_CONFIG_PATH=/workspace/.tidsvik-validation/prefix/lib/pkgconfig \
CPLUS_INCLUDE_PATH=/workspace/.tidsvik-validation/prefix/include \
cmake -S /workspace/spelmotor-37 -B /workspace/.tidsvik-validation/spelmotor37 \
  -DCMAKE_BUILD_TYPE=Release -DMOTOR_BUILD_TESTS=ON \
  -DMOTOR_BUILD_EXAMPLE=ON -DMOTOR_BUILD_EXAMPLE_3D=ON \
  -DCMAKE_PREFIX_PATH=/workspace/.tidsvik-validation/prefix

PYTHONPATH=/workspace/.tidsvik-validation/cmake-pkg \
PATH=/workspace/.tidsvik-validation/cmake-pkg/bin:$PATH \
PKG_CONFIG_PATH=/workspace/.tidsvik-validation/prefix/lib/pkgconfig \
CPLUS_INCLUDE_PATH=/workspace/.tidsvik-validation/prefix/include \
cmake --build /workspace/.tidsvik-validation/spelmotor37 --parallel 4
```

The full build succeeded, including both `motor_minimal_game` and
`motor_minimal_game_3d`. Under X11 `:99` with Mesa 25.0.7 software OpenGL 3.3
Core Profile, all eight CTests passed, including renderer, world-rendering,
window, and public-header checks:

```sh
PYTHONPATH=/workspace/.tidsvik-validation/cmake-pkg \
PATH=/workspace/.tidsvik-validation/cmake-pkg/bin:$PATH \
DISPLAY=:99 LIBGL_ALWAYS_SOFTWARE=1 MESA_GL_VERSION_OVERRIDE=3.3 \
MESA_GLSL_VERSION_OVERRIDE=330 \
MESA_SHADER_CACHE_DIR=/workspace/.tidsvik-validation/mesa-cache \
ctest --test-dir /workspace/.tidsvik-validation/spelmotor37 --output-on-failure

cd /tmp
DISPLAY=:99 LIBGL_ALWAYS_SOFTWARE=1 MESA_GL_VERSION_OVERRIDE=3.3 \
MESA_GLSL_VERSION_OVERRIDE=330 \
MESA_SHADER_CACHE_DIR=/workspace/.tidsvik-validation/mesa-cache \
/workspace/.tidsvik-validation/spelmotor37/motor_minimal_game_3d \
  --smoke --no-font
```

The 3D template smoke passed and reported the 4096-square preview alongside
its shared-border, 100-chunk, raised-object, directional-light, culling,
playground-return, and shutdown checks. I launched the interactive template
on the Cloud X11 desktop, pressed P, and visually confirmed the bounded depth
tile appeared and toggled off again. The preview showed a lighter receiver
region and a darker raised-caster region.

No Windows/MSYS2, macOS, or hardware-GPU checks were run. The visual evidence
is from Linux software rendering; no Windows result is claimed.
