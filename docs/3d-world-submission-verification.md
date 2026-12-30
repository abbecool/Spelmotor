# 3D world submission visibility verification

`submitWorld3D(world, target)` remains unfiltered. A Game can opt into
visibility filtering with `submitWorld3D(world, target, frustum)` and add
`CBounds3D` local-space bounds to entities it wants culled. Entities without
`CBounds3D` stay visible.

The public behavior test records mesh handles and model matrices. It checks a
wholly excluded box, a partially visible rotated and scaled box, an unbounded
entity, and a transform moved into view. The test first failed to compile
because the bounds component and filtered overload were absent; it passed
after both were added.

The core check ran in the MSYS2 shell on Windows:

```sh
cmake -S . -B build/t28 -G Ninja -DMOTOR_BUILD_WINDOW=OFF \
  -DMOTOR_BUILD_AUDIO=OFF -DMOTOR_BUILD_EXAMPLE=OFF \
  -DMOTOR_BUILD_EXAMPLE_3D=OFF
cmake --build build/t28 --target motor_core_tests
ctest --test-dir build/t28 --output-on-failure -R motor_core_tests
```

## Visual smoke steps

In a Game or debug harness, call the original overload with filtering off and
the overload with a `ViewFrustum3D` with filtering on. Repeat at viewport
sizes 960x600, 1280x640, and 640x1280:

1. Aim the camera down -Z and place bounded boxes fully inside, fully outside
   each left, right, bottom, top, near and far plane, and straddling each
   plane. Add an unbounded entity beyond the far plane.
2. Display a marker for each target submission and confirm boxes touching or
   crossing a plane remain submitted. Confirm wholly excluded bounded boxes
   are absent and unbounded entities remain submitted.
3. Resize between the three aspect ratios without moving boxes. Confirm
   horizontal visibility changes with the viewport while vertical field of
   view stays fixed.
4. Move, rotate and nonuniformly scale a bounded box across a frustum edge.
   Confirm the current transform controls the result and any portion in view
   keeps the box submitted.

The visual steps are documented for consumers of the API; they were not run
in this SDL-free environment.
