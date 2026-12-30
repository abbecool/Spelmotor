This template runs without external assets. To enable its HUD, supply
Heaven-Hell's `Minecraft.ttf` locally as `Minecraft.ttf` in this directory.
The font is ignored by Git and must not be redistributed. CMake copies it
beside the executable when building; it can also be copied directly into the
executable's `assets` directory to enable the HUD without rebuilding.
