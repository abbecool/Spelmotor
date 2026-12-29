# Minimal 3D Game

This template opens an OpenGL 3.3 window and draws a plane and shared colored
boxes. Left click captures the mouse. Move the mouse to look, use W/S to fly
forward and backward with the view pitch, A/D to strafe, Space to rise and
Shift to descend. Escape releases capture. The spectator has no visible body
and flies freely through the scene.

From the Spelmotor root, configure and build `motor_minimal_game_3d`. To use
this as an independent Game, copy this whole directory, including `assets`,
into the new repository and add motor as a pinned submodule:

```sh
git submodule add https://github.com/abbecool/Spelmotor.git external/motor
git -C external/motor checkout <motor-commit-sha>
cmake -S . -B build
cmake --build build --target motor_minimal_game_3d
```

Commit `.gitmodules` and the `external/motor` gitlink to record the exact
motor revision. The template runs without a font or other private assets.
Its CMake post-build step copies `assets` beside the executable.

## Manual smoke check

From the repository root, run `cmake --build build --target
motor_minimal_game_3d`, then launch `build/motor_minimal_game_3d.exe`. Left-click
to capture, pitch the view up, and hold W to confirm the camera climbs while
moving forward. Try S, A/D, and Space/Shift; release the keys and confirm the
camera stops. From the start, hold A briefly, then W for about two seconds to
fly through the box at (-1, 1, -7). Press Escape, resize the window, and
confirm rendering continues.
