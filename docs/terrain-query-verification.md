# Heightfield ground query verification

Issue #41 adds `heightfieldGroundHeight`, a renderer-independent query over a
retained `Heightfield`. It accepts world-space X/Z and an optional placement,
returns the triangle-interpolated world Y, includes the outer sample edges,
and returns `std::nullopt` for non-finite or out-of-range positions. It uses
the same upper-left to lower-right diagonal as `makeHeightfieldChunk` and
`makeHeightfieldGeometry`.

The public API test uses an asymmetric 3 by 3 synthetic Heightfield at 2 m
spacing and nonzero XYZ placement. It compares query heights with independent
barycentric interpolation of generated whole-grid triangles for both triangle
halves, shared diagonals, cell boundaries and outer corners. At a 1-cell chunk
seam, it compares the query against generated triangles from both adjacent
chunks. It also checks all four out-of-range directions.

## Linux verification

- Focused `motor_core_tests`: passed.
- Release build of the engine, tests, and 2D/3D templates: passed. The 3D
template build used `CPLUS_INCLUDE_PATH=/workspace/.tidsvik-validation/prefix/include`
because its source directly includes SDL3 while the template target does not
propagate SDL3's include directory.
- All eight CTests: passed under X11 `:99` with Mesa 25.0.7 software OpenGL.
- `motor_minimal_game_3d --smoke --no-font`: passed. The existing smoke covered
terrain chunk borders and lifecycle, lighting, shadow rendering, culling and
shutdown. The focused public API test covered the query itself.

No Windows, macOS, hardware-GPU, or separate interactive manual check was run.
