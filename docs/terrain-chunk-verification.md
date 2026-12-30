# Terrain chunk verification

## Automated behavior check

From a Windows PowerShell prompt in the motor checkout:

```powershell
$env:PATH = 'C:/msys64/ucrt64/bin;' + $env:PATH
cmake -S . -B build/t27 -G Ninja `
  -DMOTOR_BUILD_TESTS=ON -DMOTOR_BUILD_WINDOW=OFF -DMOTOR_BUILD_AUDIO=OFF `
  -DMOTOR_BUILD_EXAMPLE=OFF -DMOTOR_BUILD_EXAMPLE_3D=OFF
cmake --build build/t27 --target motor_core_tests
ctest --test-dir build/t27 -R motor_core_tests --output-on-failure
```

The chunk behavior test first failed to compile because the public chunk
functions did not exist. After implementation it passes and checks the 100
cell count, default chunking of a 250 cell grid, edge dimensions, local bounds,
matching border positions, triangle diagonal and agreement between individual
and batch generation. It also checks zero chunk size and out-of-grid requests.

## Visual smoke procedure

When using generated chunks in a 3D Game, create a flat 250 by 250 cell
Heightfield with spacing 1 m and elevations all zero. Generate the batch with
the default size, upload each chunk's geometry, and place each entity at the
chunk's returned placement. View it from above and fly across both internal
seams. The expected result is a continuous 250 by 250 m square with no gaps;
the last row and column of chunks must be half width/depth. Repeat with a
Heightfield whose elevations increase by row and verify the same rising slope
continues across each seam. This uses synthetic data and requires no private
assets.
