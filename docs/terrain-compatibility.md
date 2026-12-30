# Terrain and Game compatibility record

## Windows results

The Windows Release regression run at `07c5418` passed CTest 8/8. The
SDL-free configuration passed CTest 2/2. The 2D template launched, remained
responsive and exited with code 0. The 3D template's `--smoke` path passed
with no font and with the available system Arial font. The smoke exercises
terrain load, draw, culling, release and playground restoration through the
real OpenGL renderer.

Heaven-Hell was built and launched from an isolated Debug tree made from
tracked revisions: game `637878888cdbf40db779a3fb01c1ffc4abf37521` and a
local motor copy. The process remained responsive and exited with code 0.
Its published motor pin remained `2bb875bf528182ec16529e879f0df0068fdbee85`;
the checkout was not modified. The isolation procedure in
[`3d-verification.md`](3d-verification.md) uses archived tracked revisions so
the check does not rewrite the Game's pin.

The verified Release benchmark at the integration tip matched pixels at all
four nonblank poses for both the 100 m and 1 km synthetic areas. For the 1 km
area, filtering reduced draws from 100 to 52.9333 on average; average FPS was
555.059 filtered and 814.779 unfiltered in that run. See
[`terrain-benchmark.md`](terrain-benchmark.md) for the recorded machine and
settings. Frame-rate differences between runs are hardware and driver
measurements, not compatibility criteria.

## Coverage limits

No manual terrain flight/gameplay session was recorded. The automated 3D
smoke and benchmark cover the documented checks; the manual flight procedure
in the [3D template guide](../examples/minimal_3d/README.md#manual-flight-check)
remains an available visual check, not a completed result. Linux was not run:
WSL failed with `REGDB_E_CLASSNOTREG`, so Linux compatibility remains
unverified.

## Repeatable commands

From a Windows PowerShell prompt in the motor checkout with MSYS2 UCRT64 on
`PATH`, the standalone regression commands are:

```powershell
cmake -S . -B build/t32 -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/t32
ctest --test-dir build/t32 --output-on-failure

cmake -S . -B build/t32-free -G Ninja `
  -DMOTOR_BUILD_WINDOW=OFF -DMOTOR_BUILD_AUDIO=OFF `
  -DMOTOR_BUILD_EXAMPLE=OFF -DMOTOR_BUILD_EXAMPLE_3D=OFF
cmake --build build/t32-free
ctest --test-dir build/t32-free --output-on-failure

build/t32/motor_minimal_game_3d.exe --smoke --no-font
build/t32/motor_minimal_game_3d.exe --benchmark --no-font
```

The SDL-free configuration has no template executables. To run the 2D
template, configure with both example options on and window/audio enabled,
then run `motor_minimal_game.exe` from its build directory. The 3D template
guide documents the font-free and font-enabled smoke paths and manual
controls. The Heaven-Hell archive/build/launch commands and original pin
details are in [`3d-verification.md`](3d-verification.md).
