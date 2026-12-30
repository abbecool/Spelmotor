# Terrain benchmark results

## Machine and settings

- Windows, Intel Core Ultra 7 258V
- Intel Arc 140V GPU; device description reports 16 GB
- OpenGL 3.3, driver string `Build 32.0.101.8626`
- Release build with GCC 16.1.0 and Ninja
- 1920×1080 drawable, OpenGL swap interval 0, engine frame cap 0
- 30 warmup frames and 240 measured frames for each culling mode and area
- Deterministic synthetic Heightfield; one-metre spacing; same moving camera
  path replayed for filtered and unfiltered runs

## Results

Collected 2026-12-30 with:

```powershell
build/motor_minimal_game_3d.exe --benchmark --no-font
```

| Area | Generation | Upload | Mode | Avg FPS | 1% low FPS | Avg frame | Worst frame | Chunks loaded | Avg draws | Avg indices | Avg triangles |
| --- | ---: | ---: | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 100 m square | 0.198 ms | 0.338 ms | Unfiltered | 620.29 | 218.19 | 1.612 ms | 5.396 ms | 1 | 1 | 60,000 | 20,000 |
| 100 m square | 0.198 ms | 0.338 ms | Filtered | 791.42 | 359.31 | 1.264 ms | 3.556 ms | 1 | 1 | 60,000 | 20,000 |
| 1 km square | 25.038 ms | 43.047 ms | Unfiltered | 286.99 | 146.95 | 3.484 ms | 8.805 ms | 100 | 100 | 6,000,000 | 2,000,000 |
| 1 km square | 25.038 ms | 43.047 ms | Filtered | 806.49 | 555.77 | 1.240 ms | 2.099 ms | 100 | 52.93 | 3,176,000 | 1,058,667 |

The 100 m area contains a single chunk, so filtering cannot reduce its draw
count. Across the 1 km moving path, filtering reduced average terrain draws
from 100 to 52.93. All four sampled nonblank poses for each area produced
byte-identical RGBA images with filtering on and off. This machine is an Intel
Arc 140V and both modes exceeded the 60 FPS target in this run.

These are uncapped measurements from this machine and driver; they are not a
promise for other hardware. Normal interactive play starts with the engine's
60 FPS cap. Generation and upload are reported separately from steady-state
frame timing.

## Public behavior checks

The new `--benchmark` command is the repeatable GL behavior check. Before
fixing the 100 m Heightfield stride, its first run failed with a native heap
corruption during chunk upload. The generator now indexes the small grid with
its own row width. The passing run validates a 100 m and 1 km setup, exact
pixels at four nonblank moving-flight poses per area, and reduced average
submissions in the 1 km filtered run.

The existing real-GL regression command also passes:

```powershell
build/motor_minimal_game_3d.exe --smoke --no-font
```

It checks two load/draw/release cycles, 100 unfiltered terrain draws, the
2,000,000 triangle total, filtered submissions, playground restoration, and
shutdown with active terrain. The Release CTest suite passed all 8 tests,
including core, audio, renderer and world submission checks.
