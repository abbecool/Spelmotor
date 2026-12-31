# M3.13 shadow filtering verification

Issue #39 started from the published Spelmotor `integration/m3` revision
`3b480e4820136109d6ec7980cbc443dd33ba0fc1`, which includes directional depth
maps and material shadow sampling. Lit, shadow-enabled materials now use a
3 × 3 percentage-closer depth comparison with a receiver-angle bias. Shadows
still attenuate only direct directional light; unlit and shadow-disabled
materials keep their existing output.

## TDD and renderer checks

The red framebuffer check first found self-shadowing over 34,453 pixels on a
flat receiver under a shallow light angle. A smaller bias left 1,910 affected
pixels at the shallow angle; a slope-only bias also left 2,802 at the high
angle. The passing bias has a 0.0005 normalized depth floor and increases as
the receiver turns away from the light. The
focused renderer test now compares fixed close framebuffer views of flat and
sloped receivers at both low and high light angles. For each view it verifies
that a receiver rendered into its own depth map matches its unshadowed output
pixel for pixel, then checks that a touching off-camera box still casts a
shadow. This catches acne while keeping contacts attached.

The fixed views also verify filtered shadow edges and a darker shadow interior:
the tests require partially lit edge pixels as well as deep shadow pixels, so
the 3 × 3 filter smooths the boundary without flattening the shadow. Existing
checks continue to verify the off-camera caster, moved-box shadow, ridge
shadow, unlit and disabled output, ambient-only preservation, and OpenGL
texture-state restoration.

The focused CTest passed on Linux with Mesa 25.0.7 software OpenGL 3.3 Core
Profile. Temporary PPM captures of the four fixed shadow views were visually
inspected at `/workspace/.tidsvik-validation/shadow39/`: `flat low_shadow.ppm`,
`flat high_shadow.ppm`, `slope low_shadow.ppm` and `slope high_shadow.ppm`.
They show shadows attached to the receivers, a visible dark interior and a
narrow filtered boundary; no broad blur covered the shadow. The captures are
validation artifacts, not repository assets.

## Build and regression checks

Release configuration and full build use GCC 14.2, CMake 4.5.2, and the task
local SDL prefix under `/workspace/.tidsvik-validation`. Both the 2D and 3D
template targets are enabled. The renderer-focused test, all eight CTests and
the 3D template smoke are run under X11 `:99` with Mesa 25.0.7 software OpenGL
3.3 Core Profile. The 3D smoke is launched from `/tmp` with `--smoke --no-font`.

No Windows/MSYS2, macOS or hardware-GPU checks were run.
