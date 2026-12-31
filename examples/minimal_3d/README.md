# Minimal 3D Game

This template opens an OpenGL 3.3 window and starts with a plane and shared
colored boxes. Press T to switch to a deterministic 1 km² synthetic
Heightfield, then T again to return to the playground. Terrain chunks use
directional flat lighting and a raised colored box makes the heightfield's
elevation visible. Press L in terrain to cycle the light direction through
north, west, south and east; compare the same ridge or slope after each press
to see its faces brighten and darken. Press P to toggle a 160 by 160 pixel
debug view of the 4096 by 4096 directional depth target. In terrain it shows
the current terrain and raised box; in the playground it shows a synthetic
plane and raised box. The map covers a 300 m square centered on the
spectator in light space. Its center advances in whole shadow texels for
stable movement, follows spectator altitude, and fades shadowing through the
outer 8 percent of the map so directional light continues beyond coverage.
Left click captures the
mouse. Move the mouse to look, use W/S to fly forward and backward with the
view pitch, A/D to strafe, Space to rise and Shift to descend. Terrain flight
uses 10 m/s; hold Ctrl for 50 m/s. Press C in terrain to toggle View frustum
culling. The terrain camera far plane is 2,000 m. Escape releases the mouse.
The spectator has no visible body and flies freely through the Scene. In the
terrain Scene, press F to switch to walking at the same horizontal position;
the Visitor lands with a 1.7 m eye height. Press F again to return to flight
without changing position or view. Walking uses horizontal WASD, 1.5 m/s, and
Ctrl to run at 4 m/s. The broad synthetic course around the terrain start has
level ground and a 50-degree ridge: the default 45-degree limit blocks uphill
travel while allowing cross-slope and downhill movement. Walking stops at the
Heightfield's outer edge. T returns to the playground from either mode.

The terrain has 1,001 by 1,001 samples at 1 m spacing and 100 resident 100 m
chunks. Each chunk has its own entity, bounds and renderer-owned Mesh. Colors
are computed from the shared Heightfield samples so elevation and slope colors
match at chunk borders. Switching back releases those Meshes and removes their
entities; switching to terrain recreates them while retaining the source
Heightfield. The HUD reports loaded and visible chunks, draw and triangle
counts, plus generation and upload time. Without a local font, the same
statistics appear in the window title.

From the Spelmotor root, configure and build `motor_minimal_game_3d`. To use
this as an independent Game, copy this whole directory, including `assets`,
into the new repository and add motor as a pinned submodule:

```sh
git submodule add https://github.com/abbecool/Spelmotor.git external/motor
git -C external/motor checkout <motor-commit-sha>
cmake -S . -B build
cmake --build build --target motor_minimal_game_3d
```

Commit `.gitmodules` and the `external/motor` gitlink to record the exact motor
revision. The template runs without private assets; in that case it prints a
short setup message and keeps flight controls active while omitting the HUD.
To enable the controls and statistics overlay, copy Heaven-Hell's
`assets/fonts/Minecraft.ttf` to `examples/minimal_3d/assets/Minecraft.ttf`.
Keep that local font out of source control. The named font loader loads it at
startup. VS Code uses this template directory as the working directory. CMake
copies `assets` beside the executable when the target links. If you already
built the Game, adding the font alone won't trigger a relink. Copy it directly
to `build/assets/Minecraft.ttf` for command-line launches. The Game checks the
working directory first and the executable directory second.

## Repeatable scene and OpenGL smoke check

Build the 3D template, then run its automated real OpenGL check:

```powershell
cmake --build build --target motor_minimal_game_3d
build/motor_minimal_game_3d.exe --smoke --no-font
```

The smoke check loads and releases the terrain twice, submits each terrain
Scene to OpenGL with culling disabled, verifies 100 chunk draws plus the raised
box (101 draws and 2,000,012 triangles), checks a culled view removes
off-screen chunks, and confirms the 11
playground entities draw again after each switch. The smoke also checks
flight-to-walk landing at the same XZ, walk/run speeds, the 45-degree threshold
and steep uphill block, downhill and cross-slope travel, outer-edge clamping,
and return to flight at the same position. Run `--smoke` without `--no-font`
after placing a font at `build/assets/Minecraft.ttf` to exercise the font-enabled
path too. It prints a pass line or exits with an error.

For the walking, lighting, depth-target preview and chunk-boundary demonstration,
launch `motor_minimal_game_3d --no-font` from this directory, press T and then L
to compare the four directions; press F to walk and run the synthetic course,
and press P to show or hide the bounded depth preview. The preview displays
the current shadow depth map, including terrain chunks and the raised box in
the terrain Scene; the terrain map is refreshed before its color draw every
frame, whether the preview is visible or not. In the playground, the preview
uses a synthetic receiver plane and raised caster. The map follows the
spectator's position and altitude. The template's
synthetic Heightfield uses shared
edge samples across all indexed chunks; startup checks matching world-space
edge positions and elevations. Its `--smoke --no-font` path additionally
checks that the four-direction lighting changes framebuffer pixels, that a
raised box is submitted with the terrain, and that an off-camera synthetic box
changes the visible receiver pixels through a shadow, moving the box moves the
shadow, frustum culling and return to the playground still work, and terrain
resources unload cleanly. The renderer tests also check a synthetic ridge
shadow and that unlit/disabled materials retain their output. No game assets
are needed for this check.
Linux run details and verification evidence are in
[`docs/terrain-lighting-verification.md`](../../docs/terrain-lighting-verification.md).
Shadow behavior and exact checks are recorded in
[`docs/shadow-casting-verification.md`](../../docs/shadow-casting-verification.md).
Viewer-centered coverage and its boundary fade are recorded in
[`docs/shadow-coverage-verification.md`](../../docs/shadow-coverage-verification.md).

## Repeatable terrain benchmark

Run the uncapped comparison at 1920×1080 with the real OpenGL driver:

```powershell
build/motor_minimal_game_3d.exe --benchmark --no-font
```

The benchmark disables the frame cap and OpenGL vsync, loads a 100 m square
then a 1 km square, and replays the same deterministic moving camera path with
frustum filtering off and on. It prints sample generation, chunk geometry,
colouring, GL upload, ECS setup and CPU geometry disposal as separate setup
timings, then average FPS, 1% low FPS, average and worst frame time, resident
chunks, and average submitted draws, indices and triangles. Frame timing starts
before `beginFrame` and ends after `endFrame`, including scene submission and
presentation; setup timing is outside this interval. Four nonblank poses per square are rendered outside the
timed runs; their RGBA pixels must match exactly between modes. The 100 m case
has one chunk and cannot reduce submissions. The 1 km case must submit fewer
draws with filtering enabled. The measured run and machine details are in
[`docs/terrain-benchmark.md`](../../docs/terrain-benchmark.md).

## Repeatable HUD smoke check

1. Start without the font in either location. Confirm that statistics update
   in the window title and that the camera can still fly.
2. Supply the font as described above and restart. Confirm that the controls,
   scene counts and renderer statistics are readable over the scene and FPS
   updates after about one second.
3. Resize to 800×480 and then 560×360. Check that the entire panel stays
   visible while you move and look around.

## Manual flight check

From the repository root, run `cmake --build build --target
motor_minimal_game_3d`, then launch `build/motor_minimal_game_3d.exe`. Left-click
to capture, pitch the view up, and hold W to confirm the camera climbs while
moving forward. Try S, A/D, and Space/Shift; release the keys and confirm the
camera stops. From the start, hold A briefly, then W for about two seconds to
fly through the box at (-1, 1, -7). Press Escape, resize the window, and
confirm rendering continues. Press T for terrain and C to compare culling on
and off along the same flight path.
