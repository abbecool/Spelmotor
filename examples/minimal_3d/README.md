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
motor revision. The template runs without private assets; in that case it
prints a short setup message and keeps flight controls active while omitting
the HUD. To enable the controls and FPS overlay, copy Heaven-Hell's
`assets/fonts/Minecraft.ttf` to `examples/minimal_3d/assets/Minecraft.ttf`.
Keep that local font out of source control. The existing named font loader
loads it at startup. VS Code uses this template directory as the working
directory. CMake copies `assets` beside the executable when the target links.
If you already built the Game, adding the font alone won't trigger a relink.
Copy it directly to `build/assets/Minecraft.ttf` for command-line launches.
The Game checks the working directory first and the executable directory second.

## Repeatable HUD smoke check

1. Start without the font in either location. Confirm that the startup
   message identifies the expected path and that the camera can still fly.
2. Supply the font as described above and restart. Confirm that the controls
   are readable over the boxes and FPS updates after about one second.
3. Resize to 800×480 and then 560×360. Check that the entire panel stays
   visible while you move and look around.

## Manual flight check

From the repository root, run `cmake --build build --target
motor_minimal_game_3d`, then launch `build/motor_minimal_game_3d.exe`. Left-click
to capture, pitch the view up, and hold W to confirm the camera climbs while
moving forward. Try S, A/D, and Space/Shift; release the keys and confirm the
camera stops. From the start, hold A briefly, then W for about two seconds to
fly through the box at (-1, 1, -7). Press Escape, resize the window, and
confirm rendering continues.
