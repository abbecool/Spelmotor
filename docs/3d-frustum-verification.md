# Camera frustum verification

## Public behavior checks

`motor_core_tests` exercises the public `AABB3D` and `ViewFrustum3D` APIs
without SDL or OpenGL. The first test build failed because
`motor/ViewFrustum3D.hpp` did not exist. After adding the API, the same test
passed. It checks boxes inside and outside each of the six camera planes,
boxes touching the near and far planes, an enclosing box, wide and tall
viewport aspects, and a translated, rotated, nonuniformly scaled local box.

Run the SDL independent test from the repository root:

```powershell
clang++ -std=c++20 -Iinclude tests/test_core.cpp `
  src/Camera2D.cpp src/Collisions.cpp src/Physics.cpp src/Quadtree.cpp `
  src/RandomArray.cpp src/SpriteDefinition.cpp src/Vec2.cpp `
  -o build/motor_core_tests
build/motor_core_tests
```

The regular Windows core configuration can also be used:

```powershell
cmake -S . -B build/core -DMOTOR_BUILD_WINDOW=OFF -DMOTOR_BUILD_AUDIO=OFF `
  -DMOTOR_BUILD_EXAMPLE=OFF -DMOTOR_BUILD_EXAMPLE_3D=OFF
cmake --build build/core
ctest --test-dir build/core --output-on-failure
```

## Visual smoke steps

The frustum helper is a Game-side query and is not wired into the minimal 3D
template's submission path. In a Game or debug harness that uses it to mark
visible boxes, repeat this check at 960×600, 1280×640, and 640×1280:

1. Aim the camera down -Z and place boxes fully inside, fully outside each
   left, right, bottom, top, near and far plane, and straddling each plane.
2. Display the query result beside each box or color visible boxes green and
   rejected boxes red. Confirm the results match the rendered camera view;
   boxes that touch or cross a plane remain marked visible.
3. Resize between the three aspect ratios without moving the boxes. Confirm
   horizontal visibility changes with the viewport while vertical field of
   view stays fixed.
4. Repeat with a translated, rotated and nonuniformly scaled box. Confirm a
   box with any portion in view stays marked visible.

These visual steps are documented for consumers of the API; they were not run
in this SDL-free environment.
