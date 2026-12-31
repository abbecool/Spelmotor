# Heightfield character movement verification

Spelmotor #44 adds `CCharacterMovement3D` and
`updateHeightfieldCharacterMovement`. Input uses view-space right/forward
axes, the direction uses yaw in radians only, and `running` selects the
configured speed. A grounded character is snapped to the same triangle query
used by terrain contact, including at generated chunk seams. Horizontal
coordinates are clamped to the Heightfield's outer sample edges.

## Automated checks

Starting from engine integration/m3 `e1f670a768f1d068e21c5720665d3fec5d8c14c3`,
the Release build used GCC 14.2, CMake 4.5.2, and the task-local SDL3/Mesa
prefix. The focused `motor_core_tests` cover equal displacement for equal
elapsed time under different frame partitions, configurable running and
walking speed switches, downhill contact while crossing a generated chunk
seam, normalized diagonal movement, and stopping at an outer corner. The
public-header test also compiles the new component and update function through
`motor/Motor.hpp`.

Commands (from the repository root; the C++ include flag makes the task-local
SDL headers visible to the existing minimal 3D template target):

```sh
cmake -S . -B /tmp/spelmotor-44-build -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_PREFIX_PATH=/workspace/.tidsvik-validation/prefix \
  -DCMAKE_CXX_FLAGS=-I/workspace/.tidsvik-validation/prefix/include
cmake --build /tmp/spelmotor-44-build -j2
PATH=/workspace/.tidsvik-validation/xvfb-prefix/usr/bin:$PATH \
  LD_LIBRARY_PATH=/workspace/.tidsvik-validation/prefix/lib:/workspace/.tidsvik-validation/prefix/lib/x86_64-linux-gnu:$LD_LIBRARY_PATH \
  LIBGL_ALWAYS_SOFTWARE=1 \
  /workspace/.tidsvik-validation/xvfb-prefix/usr/bin/xvfb-run -a \
    -s '-screen 0 1280x1024x24' \
    /tmp/spelmotor-phase3-tools/bin/ctest --test-dir /tmp/spelmotor-44-build --output-on-failure
PATH=/workspace/.tidsvik-validation/xvfb-prefix/usr/bin:$PATH \
  LD_LIBRARY_PATH=/workspace/.tidsvik-validation/prefix/lib:/workspace/.tidsvik-validation/prefix/lib/x86_64-linux-gnu:$LD_LIBRARY_PATH \
  LIBGL_ALWAYS_SOFTWARE=1 \
  /workspace/.tidsvik-validation/xvfb-prefix/usr/bin/xvfb-run -a \
    -s '-screen 0 1280x1024x24' \
    /tmp/spelmotor-44-build/motor_minimal_game_3d --smoke --no-font
```

All eight engine CTests passed under Xvfb with software OpenGL 4.5 Core Profile
on Mesa 25.0.7. The synthetic 3D template entry point passed its GL smoke,
covering terrain and rendering regressions. The direct core test passed. No
Windows, macOS, hardware-GPU, or separate interactive manual check was run;
those platforms are not claimed as verified.

## #45 Configurable uphill limit

`CCharacterMovement3D::maxUphillAngleRadians` defaults to 45 degrees. During
grounded motion, the updater checks the requested horizontal direction against
the normal of every rendered Heightfield triangle crossed by the move. It
stops an over-limit uphill move at its starting horizontal position and keeps
the character grounded; downhill and cross-slope travel remain available.
Values must be finite and between 0 and 90 degrees inclusive.

Focused ECS assertions use synthetic Heightfields. They cover 44, 45 and 46
degree uphill faces; a custom 30 degree limit; downhill and cross-slope travel
on a 60 degree face; and a diagonal climb that crosses cell and triangle
boundaries at and above the default threshold. The above-limit cases assert
that the character does not slide.

The public test was added first and failed on the 46 degree uphill case before
the implementation. It passed after the directional face checks were added.
With GCC 14.2, CMake 4.5.2 and the task-local SDL3 prefix, the Release build of
the engine, tests and both templates passed. `motor_core_tests` passed, all
8/8 CTests passed on X11 `:99` using Mesa 25.0.7 software OpenGL, and the actual
3D template entry point `/tmp/spelmotor-45-build/motor_minimal_game_3d
--smoke --no-font` passed from `/tmp`. The GL smoke covered the integrated
terrain, lighting, shadows, culling and shutdown path; uphill movement itself
is checked by the focused CPU ECS tests.

No Windows, macOS, hardware-GPU, or separate interactive manual check was run.
