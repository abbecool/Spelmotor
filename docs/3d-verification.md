# First playable verification

This file preserves the first-playable milestone's revision-specific
evidence. The later terrain compatibility run and its coverage limits are in
[`terrain-compatibility.md`](terrain-compatibility.md); the terrain workflow
is in [`terrain-integration.md`](terrain-integration.md).

The post-review motor candidate was `f202aa6c46f80c709810cfdd4202ffc36bb3ce02`.
The isolated Heaven-Hell build used that revision. The original milestone
checks used `b103922`.

## Review regression checks

Against `7ce5b69`, the new tests exposed changed Wheel and Quit event
numbers, a first frame that included startup time, queued 2D draws covering
later 3D draws, and a second 3D pass clearing depth. The corrected engine
passed all eight Windows tests including these cases and both SDL-free tests.
Fresh configurations also confirmed that enabling the 2D example in an
embedded project leaves 3D off, and disabling 2D alone in a standalone
windowed build leaves 3D on.

The HUD originally showed uncapped throughput. After switching to elapsed
frame intervals, the resized Game showed 60 FPS at both 800x480 and 560x360.
The isolated Heaven-Hell rerun showed menu labels, New Game, gameplay
sprites, counters and scrolling after D input. Both the unmodified executable
and the separate frame capture probe exited successfully.

## Platform coverage

Windows checks used MSYS2 UCRT64, GNU C++ 16.1.0, CMake and Ninja. The Linux
checks remain open: the available WSL launch failed with
`REGDB_E_CLASSNOTREG`.

## Repeatable checks

Fresh Windows template build:

```powershell
$env:PATH = 'C:\msys64\ucrt64\bin;' + $env:PATH
cmake -S . -B build/template21 -G Ninja -DCMAKE_BUILD_TYPE=Debug `
  -DCMAKE_CXX_COMPILER='C:/msys64/ucrt64/bin/g++.exe' `
  -DCMAKE_MAKE_PROGRAM='C:/msys64/ucrt64/bin/ninja.exe' `
  -DMOTOR_BUILD_TESTS=OFF -DMOTOR_BUILD_EXAMPLE=ON -DMOTOR_BUILD_EXAMPLE_3D=ON
cmake --build build/template21 --target motor_minimal_game motor_minimal_game_3d
```

Both template executables built successfully (22 Ninja actions).

Run the regression suites from the repository root with the same PATH.

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build -j 4
ctest --test-dir build --output-on-failure
cmake -S . -B build/free21 -G Ninja -DMOTOR_BUILD_WINDOW=OFF -DMOTOR_BUILD_AUDIO=OFF -DMOTOR_BUILD_EXAMPLE=OFF -DMOTOR_BUILD_EXAMPLE_3D=OFF
cmake --build build/free21 --clean-first
ctest --test-dir build/free21 --output-on-failure
```

The engine-only build with window, audio and examples disabled also passed
CTest 2/2 after `--clean-first`. The integrated candidate passed CTest 8/8,
including the public consumer, input and 3D depth ordering checks.

## 3D frame statistics

`motor_renderer3d_tests` checks the public `Renderer3D::stats()` result. Its
statistics case makes two box draws and one plane draw in separate 3D passes,
queues a 2D rectangle in the same frame, and attempts an invalid mesh draw.
Expected totals are 3 draw calls, 78 submitted indices and 26 triangles.
The following empty frame must report zero for all three fields. This is a
repeatable framebuffer-backed smoke check and needs no private assets:

```powershell
$env:PATH = 'C:\msys64\ucrt64\bin;' + $env:PATH
cmake -S . -B build/stats -G Ninja -DCMAKE_BUILD_TYPE=Debug `
  -DCMAKE_CXX_COMPILER='C:/msys64/ucrt64/bin/g++.exe' `
  -DCMAKE_MAKE_PROGRAM='C:/msys64/ucrt64/bin/ninja.exe' `
  -DMOTOR_BUILD_TESTS=ON -DMOTOR_BUILD_EXAMPLE=OFF -DMOTOR_BUILD_EXAMPLE_3D=OFF
cmake --build build/stats --target motor_renderer3d_tests
ctest --test-dir build/stats -R '^motor_renderer3d_tests$' --output-on-failure
```

For the embedding check, put `cmake_minimum_required(VERSION 3.20)`,
`project(verify LANGUAGES CXX)` and `add_subdirectory(../.. motor)` on separate
lines in `build/embed21/CMakeLists.txt`. Run
`cmake -S build/embed21 -B build/embed21/out -G Ninja` with a fresh cache.
The wrapper configured successfully with
`MOTOR_BUILD_TESTS`, `MOTOR_BUILD_EXAMPLE` and `MOTOR_BUILD_EXAMPLE_3D` off.
It exposed the `motor` library without adding template or test executables.

Heaven-Hell compatibility used an isolated temporary tree made from the
tracked Heaven-Hell revision `637878888cdbf40db779a3fb01c1ffc4abf37521` and a
local motor archive at `f202aa6`. The original
`C:\repos\Heaven-Hell` submodule pin stayed at
`2bb875bf528182ec16529e879f0df0068fdbee85`.

To repeat the check, use a fresh temporary directory. From the Spelmotor root,
export both tracked trees before configuring the Game.

```powershell
$env:PATH = 'C:\msys64\ucrt64\bin;' + $env:PATH
$hh = Join-Path $env:TEMP ("heavenhell-21-" + [guid]::NewGuid())
New-Item -ItemType Directory -Path $hh -ErrorAction Stop
git -C C:/repos/Heaven-Hell archive --format=zip -o "$hh/game.zip" 637878888cdbf40db779a3fb01c1ffc4abf37521
Expand-Archive "$hh/game.zip" $hh
git archive --format=zip -o "$hh/motor.zip" f202aa6
Expand-Archive "$hh/motor.zip" "$hh/motor"
cmake -S $hh -B "$hh/build" `
  -G Ninja -DCMAKE_BUILD_TYPE=Debug `
  -DCMAKE_CXX_COMPILER='C:/msys64/ucrt64/bin/g++.exe' `
  -DCMAKE_MAKE_PROGRAM='C:/msys64/ucrt64/bin/ninja.exe' `
  -DHEAVENHELL_BUILD_GAME=ON -DBUILD_TESTING=OFF
cmake --build "$hh/build"
Start-Process "$hh/run/Debug/heavenhell.exe" -WorkingDirectory "$hh/run/Debug"
```

Result: Heaven-Hell compiled and linked in 47 Ninja actions. Its unmodified
executable stayed alive for a 2 second startup smoke. A separate local probe
executable wrapped `SDL_GL_SwapWindow` and captured the menu at 250 ms and
gameplay at 1.5 seconds. The menu showed title and button sprites with labels;
clicking NEW GAME at scaled coordinates (64, 64) opened gameplay, where hearts,
terrain sprites and counter text were visible. Holding D for about 700 ms
scrolled the view about 64 pixels. The probe and local motor copy stayed in the
temporary tree and did not change Heaven-Hell's pin.

## Input and rendering observations

SDL event injection and framebuffer captures in the minimal 2D Game showed a
`D` press moving the sprite from (320, 180) to (386, 180). The position held
after key release and a window resize from 640x360 to 720x400.

The first HUD check failed. FPS was outside the window at 960x600 and the
controls disappeared at 800x480. After using drawable pixels for resize
handling and grouping the overlay in one panel, repeat the
[HUD smoke check](../examples/minimal_3d/README.md#repeatable-hud-smoke-check).
Captures at 960x600, 800x480 and 560x360 showed the local-font
controls and FPS overlay. A click captured the mouse; a 285-pixel relative
mouse movement changed the view; W moved the spectator; focus loss released
capture. The original uncapped readings were 187 and 252. The HUD remained
visible over the plane and boxes. Depth ordering was verified in the renderer
tests.

The HUD font is optional and stays local: copy Heaven-Hell's
`assets/fonts/Minecraft.ttf` to `examples/minimal_3d/assets/Minecraft.ttf` for
VS Code, or `build/assets/Minecraft.ttf` for a command-line launch from the
repository root. The 3D template checks the working directory and executable
directory. Without the font it prints a setup hint and flight still works.

## Minimal 3D terrain Scene smoke

The 3D template's `--smoke` mode exercises the same terrain loading,
submission, culling and cleanup functions as interactive T scene switching.
It uses a real OpenGL context and public ECS/Renderer3D queries. On Windows,
configure with the toolchain above and run:

```powershell
cmake -S . -B build/t30 -G Ninja -DCMAKE_BUILD_TYPE=Debug `
  -DCMAKE_CXX_COMPILER='C:/msys64/ucrt64/bin/g++.exe' `
  -DCMAKE_MAKE_PROGRAM='C:/msys64/ucrt64/bin/ninja.exe' `
  -DMOTOR_BUILD_TESTS=ON -DMOTOR_BUILD_EXAMPLE=OFF -DMOTOR_BUILD_EXAMPLE_3D=ON
cmake --build build/t30
ctest --test-dir build/t30 --output-on-failure
build/t30/motor_minimal_game_3d.exe --smoke --no-font
```

Each of two cycles loads and releases 100 terrain entities and 100 Meshes.
The no-culling pass must report 100 draws and 2,000,000 triangles; a known
camera pose at (500, 90, 500) must draw some but fewer than 100 chunks; the
playground return must report 11 draws. The first smoke run exposed a harness
error because stats are per-frame and the test had not started a new frame for
each scene. Adding the expected `beginFrame`/`endFrame` boundaries made the
public count checks pass. Both `--smoke --no-font` and the font-enabled
`--smoke` path passed on Windows with OpenGL 3.3. The latter used a temporary
system TTF in the ignored build output directory; no font was added to the
repository. Shutdown is shared with the interactive quit path and releases any
resident terrain Meshes. It leaves the cached box and plane to Renderer3D
destruction because `releaseMesh` rejects those protected handles. The smoke
keeps terrain resident while invoking this cleanup, then exits normally. The
renderer integration test also checks that release attempts for both protected
primitives are rejected. The complete configured CTest suite passed 8/8.

## Launch and remaining gaps

At `421bee5`, only one VS Code launch profile existed. The final candidate has
separate build and launch profiles for both templates. Their dependency graphs
were parsed, task commands and arguments were expanded, and the two programs
launched with their configured working directories and expected window titles.
Debugger breakpoints reached SDL presentation in both profiles. The actual
VS Code F5 interaction was not automated. Linux build and launch behavior
remains unverified.
