# M3.13 viewer-centered shadow coverage verification

Issue #40 started from Spelmotor `integration/m3` at
`2b224dce69982be530307fd9a64a1d4b7574139d`, after #39 was closed. The
existing 4096 by 4096 directional depth target now covers a 300 m square in
light space around the viewer. A new `DirectionalShadowCoverage3D` helper
builds the orthographic light matrix and snaps its two map-plane center
coordinates to whole shadow texels. It follows the viewer's depth coordinate
as altitude changes. The sampler fades the direct-light shadow term across the
outer 8 percent of the map and returns to full directional light outside it;
ambient light is unchanged. This keeps the single directional light active
past the finite map without a dark cutoff band.

## TDD and checks

The helper's core test covers the fixed 4096 resolution and 300 m extent,
matrix stability below half a texel, one-texel movement at the next snap,
repeatability at an identical pose, and depth movement after changing
altitude. A renderer test uses an oblique light, synthetic receiver plane and
raised caster at the real OpenGL shadow-pass and framebuffer seams. It first
failed with the pre-fade shader (interior and near-edge shadow dimming were
both 90). With the fade added, it verifies an interior shadow, progressively
reduced dimming at 10 m inside the boundary, lower dimming at the edge, and no
shadow dimming outside. The #38 renderer coverage for an off-camera caster,
moving caster, ridge, disabled shadows, unlit materials and ambient-only
materials remains in the same suite.

The 3D template preview computes the shadow matrix from the current spectator
position on every frame. Its smoke check also exercises interior, boundary,
outside and changed-altitude poses and verifies that the shadow matrix follows
each one.

Release configuration used GCC 14.2 and CMake 4.5.2 with the existing
task-local SDL prefix under `/workspace/.tidsvik-validation`. The 2D and 3D
template targets built. Under X11 `:99` with Mesa 25.0.7 software OpenGL 4.5
Core Profile, all 8/8 CTests passed. The 3D template's real OpenGL smoke
passed, including off-camera and moving box shadow receiver checks, the 4096
depth preview, two terrain cycles, lighting, culling, scene return and
shutdown. The smoke was run from `/tmp`:

```sh
PYTHONPATH=/workspace/.tidsvik-validation/cmake-pkg \
PATH=/workspace/.tidsvik-validation/cmake-pkg/bin:$PATH \
DISPLAY=:99 ctest --test-dir /workspace/.tidsvik-validation/spelmotor40 \
  --output-on-failure

cd /tmp
DISPLAY=:99 /workspace/.tidsvik-validation/spelmotor40/motor_minimal_game_3d \
  --smoke --no-font
```

These checks use Mesa software rendering, not a hardware GPU. No Windows/MSYS2
or macOS run and no hardware-GPU manual flight check were performed.

## Camera-flight framebuffer sweep

The renderer test exercises the coverage matrix through the real shadow-depth
and color framebuffer seams while the camera moves. A fixed-world receiver
and caster are captured with the camera following viewer positions at
light-space flight coordinates 0, 140, 150 and 160 m, with viewer altitude
70 m. Receiver dimming fades at the edge and reaches the unshadowed
directional-light baseline at 160 m.

A second sequence captures baseline and shadowed frames at viewer positions
(z, altitude) = (0, 5), (37.5, 5), (112.5, 5), (149, 5), (186.5, 25) and
(224, 5) metres. The synthetic receiver and raised caster travel with the
camera; the box is checked outside the view at every pose while its shadow
must remain visible on the receiver. For the first four consecutive poses,
the shadowed frame may differ by at most 5 percent of pixels and total shadow
dimming may vary by at most 25 percent. Every pose must retain more than 2,000
RGB counts of receiver dimming. The high-altitude and reset captures verify
that the off-camera caster and visible receiver continue to render after the
coverage depth center changes.

This is deterministic synthetic framebuffer evidence, not an interactive
manual flight or hardware-GPU check.
