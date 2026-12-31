# Terrain face query verification

Issue #42 adds `heightfieldGroundFace`, which returns the rendered Heightfield
triangle's world-space height, upward unit normal, and inclination from world-up
in radians. It shares the ground-height query's cell, diagonal, edge and
out-of-bounds selection. Face slopes are computed from the Heightfield's
physical sample spacing.

## TDD and checks

- Red: building `motor_core_tests` after adding the public behavior tests failed
  because `motor::heightfieldGroundFace` did not exist.
- Green: the focused `motor_core_tests` target built and passed after the
  implementation. The tests check a horizontal face, positive and negative
  X-facing slopes with known `atan(0.5)` inclination for 2 m sample spacing,
  diagonal and outer-edge selection, and out-of-bounds results.
- Release build: `cmake --build build -j2` passed for motor, all test targets,
  and both minimal game examples.
- CTest: `DISPLAY=:99 ctest --test-dir build --output-on-failure` passed 8/8.
  CTest without `DISPLAY` cannot initialize SDL's video device in this
  container; using the existing X11 display resolved that environment issue.
- Graphics smoke: `DISPLAY=:99 build/motor_minimal_game_3d --smoke --no-font`
  passed on Mesa 25.0.7, OpenGL 4.5 Core. The smoke reported passing terrain
  border, lighting, shadow, view transition and shutdown checks.

These are Linux container results. No Windows or native-hardware checks were
run for this change.
