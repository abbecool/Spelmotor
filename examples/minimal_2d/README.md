# Minimal 2D Game

This is the moving sprite Game template. It has its own entry point, CMake
target and sprite asset. From the Spelmotor root, configure and build
`motor_minimal_game`.

To use it in a separate repository, copy this directory into the Game, add
Spelmotor as a submodule, and check out the motor commit you want to pin:

```sh
git submodule add https://github.com/abbecool/Spelmotor.git external/motor
git -C external/motor checkout <motor-commit-sha>
cmake -S . -B build
cmake --build build --target motor_minimal_game
```

Commit `.gitmodules` and the `external/motor` gitlink to record the pin. Start
the executable with the build directory as its working directory so the
copied `assets/player.png` path resolves.
