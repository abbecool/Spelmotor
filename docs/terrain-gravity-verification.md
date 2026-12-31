# Heightfield character gravity verification

Issue #43 adds `CCharacterGravity3D` and `updateHeightfieldGravity` for ECS
entities with a `CTransform3D`. Each character stores vertical velocity,
grounded state and the distance from its transform origin to its feet. The
update integrates gravity and resolves the feet against
`heightfieldGroundHeight`, which uses the same interpolated triangles as the
rendered Heightfield. Characters outside the Heightfield continue to fall.

The focused public ECS test uses a synthetic flat Heightfield and covers a
fall from height, initial penetration, repeated resting updates, and two
different airborne frame intervals. It checks that contact places the feet on
the surface, sets grounded state, and clears downward velocity.

## Linux verification

- Focused `motor_core_tests`: passed.
- Release build of Spelmotor, tests and 2D/3D templates: passed. The 3D
  template build used the task-local SDL include prefix because its source
  includes SDL3 directly.
- All eight CTests: passed on Linux under X11 `:99` with Mesa 25.0.7 software
  OpenGL.
- `motor_minimal_game_3d --smoke --no-font`: passed with the real OpenGL
  context. This template smoke covers terrain, lighting, shadows, culling and
  shutdown; gravity behavior itself is covered by the focused CPU ECS test.

No Windows, macOS, hardware-GPU or separate interactive manual check was run.
