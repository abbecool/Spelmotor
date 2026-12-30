# motor

motor is a C++20 engine library. The directory can be built on its own or
included by a Game with `add_subdirectory`; the consuming Game owns `main()`
and decides how its loop updates input, simulation and drawing.

See the [Fållnäs plan](docs/fallnas.md) for how a future independent Game
can use the terrain support. The engine/Game boundary is described in
[ADR 0004](docs/adr/0004-separate-terrain-geometry-from-game-content.md).

## Prerequisites

Use CMake 3.15 or newer and a C++20 compiler. The windowed example and the
window and renderer parts of motor require SDL3 3.4.0 or newer, plus
SDL3_image and SDL3_ttf CMake packages. Audio builds require SDL3 and
SDL3_mixer. Both standalone examples are enabled by default and require
window and audio builds.

On Windows, use MSYS2 UCRT64. In its UCRT64 terminal, update MSYS2 and install
the compiler, CMake, Ninja, debugger, and SDL3 packages:

```sh
pacman -Syu
pacman -S mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-ninja mingw-w64-ucrt-x86_64-gdb
pacman -S mingw-w64-ucrt-x86_64-sdl3 mingw-w64-ucrt-x86_64-sdl3-image mingw-w64-ucrt-x86_64-sdl3-mixer mingw-w64-ucrt-x86_64-sdl3-ttf
```

If MSYS2 asks you to close the terminal after updating, reopen UCRT64 and run
`pacman -Syu` again before installing packages. These SDL packages provide the
SDL3, SDL3_image, SDL3_mixer, and SDL3_ttf CMake packages used by the window,
renderer, and audio builds.

## Build motor by itself

From a clone of this repository, configure and build the `motor` directory:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build
(cd build && ctest --output-on-failure)
```

```powershell
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build
Push-Location build
ctest --output-on-failure
Pop-Location
```

When configured as the source directory, CMake enables motor's core test and
the `motor_minimal_game` and `motor_minimal_game_3d` examples. The 2D example
creates a window with a small sprite; hold WASD or the arrow keys to move it.
The 3D example draws a plane and colored boxes and lets you fly using the
mouse and keyboard. Their sources, CMake files, instructions and assets are
under `examples/minimal_2d/` and `examples/minimal_3d/`. CMake copies each
template's assets beside its executable.

`MOTOR_BUILD_EXAMPLE` and `MOTOR_BUILD_EXAMPLE_3D` are independent options.
Both default to ON for standalone builds with window and audio support and
OFF when motor is embedded. For an SDL-free build, disable both as shown
below. Run each Game from the build directory.

```bash
(cd build && ./motor_minimal_game)
(cd build && ./motor_minimal_game_3d)
```

```powershell
Push-Location build
.\motor_minimal_game.exe
.\motor_minimal_game_3d.exe
Pop-Location
```

## Launch a Game from VS Code on Windows

With the MSYS2 UCRT64 toolchain installed as described above, open this folder
in VS Code with the Microsoft C/C++ extension. In **Run and Debug**, choose
**Spelmotor: 2D Game (Windows)** or **Spelmotor: 3D Game (Windows)** and press
F5. Each choice configures the shared `build/vscode/` directory, builds its
matching Game target, then launches from that template's source directory so
relative `assets/` paths resolve to the right Game. The configure step enables
both targets, so you can switch launch choices without changing files by hand.

The command-line configure, build and run commands above remain available.

For only the platform-independent library and test, SDL packages are not
needed:

```bash
cmake -S . -B build-core \
  -DMOTOR_BUILD_WINDOW=OFF -DMOTOR_BUILD_AUDIO=OFF \
  -DMOTOR_BUILD_EXAMPLE=OFF -DMOTOR_BUILD_EXAMPLE_3D=OFF
cmake --build build-core
(cd build-core && ctest --output-on-failure)
```

```powershell
cmake -S . -B build-core `
  -DMOTOR_BUILD_WINDOW=OFF -DMOTOR_BUILD_AUDIO=OFF `
  -DMOTOR_BUILD_EXAMPLE=OFF -DMOTOR_BUILD_EXAMPLE_3D=OFF
cmake --build build-core
Push-Location build-core
ctest --output-on-failure
Pop-Location
```

## Start a Game with motor

Keep the Game's rules, assets, components and entry point in its own project.
Add motor as a source dependency and link the Game executable to the `motor`
target:

```cmake
add_subdirectory(external/motor)
add_executable(my_game src/main.cpp)
target_link_libraries(my_game PRIVATE motor)
```

Because motor is a static library target, building `my_game` builds the needed
motor sources as part of the same CMake build. The example shows the public
entry points together: construct `motor::Engine`, create a `motor::ECS<>`,
read `engine.window().pollEvent()`, update Game-defined bindings and ECS data,
then call `engine.beginFrame()`, use `motor::renderEcsPresentation()` and call
`engine.endFrame()`. A Game does not need `motor::SceneManager` or physics to
use those facilities. Tests and both examples are enabled by default only
when `motor/` itself is the CMake source directory; a Game adding motor as a
subdirectory builds neither unless it opts in. `MOTOR_BUILD_EXAMPLE` still
controls the 2D `motor_minimal_game` target; `MOTOR_BUILD_EXAMPLE_3D` controls
`motor_minimal_game_3d`.

## Upgrading 2D contact handlers

`motor::Collisions::step` now reports contacts synchronously without resolving
them. An observer can leave both position and velocity unchanged. To keep the
previous response, use the same ECS world that you passed to `collisions`
and resolve each solid immediately before your Game handles it.

```cpp
collisions.step([&](const motor::Contact& contact)
{
    if (!contact.trigger)
    {
        motor::resolveBodyCollision(world, contact.first, contact.second,
                                    contact.overlap);
    }
    handleContact(contact);
});
```

Here `handleContact` is your Game's existing callback. Handle triggers in
the same callback without resolving them. A trigger can add a physics body
that affects a later solid in the same step.
