# Integrate Heightfield terrain in a Game

The Game owns elevation data, its coordinate reference, colour policy and
chunk lifetime. motor turns a rectangular `Heightfield` into indexed geometry
and local bounds without needing a window or renderer. A Game can build the
whole grid with `makeHeightfieldGeometry`, or generate just the resident
pieces with `makeHeightfieldChunk` / `makeHeightfieldChunks`.

## Generate, colour and place

Samples are row-major: `row * columns + column`. Columns advance along +X,
rows along +Z, elevation is +Y, and `spacing` is the horizontal distance in
metres between samples. A 3 by 3 grid at 1 m spacing covers 2 by 2 cells:

```cpp
motor::Heightfield field{3, 3,
                         {0.0f, 0.2f, 0.4f,
                          0.5f, 0.7f, 0.9f,
                          1.0f, 1.2f, 1.4f},
                         1.0f};
auto chunks = motor::makeHeightfieldChunks(field, 1);
```

Each chunk has white vertices, local-space geometry and bounds, and a
`placement` in Heightfield coordinates. Adjacent chunks include their shared
edge samples. Compute colour from the original Heightfield and the sample's
global row and column (including neighbours across chunk borders), then write
it to each `chunk.geometry.vertices` entry. This makes an appearance rule
deterministic at every seam. For example, a Game can map low and high
elevations to two colours and interpolate between them; slope shading can
also use neighbouring source samples.

## Upload, submit and release

Create Meshes on the renderer thread and outside a 3D pass. `createMesh`
uploads synchronously, so the Game can discard the temporary geometry after
upload. Keep the source Heightfield if gameplay needs later elevation
queries. A chunk entity uses the returned placement and bounds:

```cpp
const motor::MeshHandle mesh = renderer.createMesh(chunk.geometry);
const auto entity = world.addEntity();
motor::CTransform3D transform;
transform.position = chunk.placement;
world.addComponent<motor::CMesh>(entity, mesh);
world.addComponent<motor::CTransform3D>(entity, transform);
world.addComponent<motor::CBounds3D>(
    entity, motor::CBounds3D{chunk.bounds.minimum, chunk.bounds.maximum});
```

Call `submitWorld3D(world, renderer)` to submit everything. To opt into
frustum filtering, call `submitWorld3D(world, renderer, frustum)`; bounded
entities outside the view are skipped, intersecting bounds and entities
without `CBounds3D` are retained. The unfiltered overload remains available.
Release each resident Mesh with `renderer.releaseMesh(mesh)` on the renderer
thread and outside a pass when its chunk is unloaded. Renderer shutdown also
releases remaining user Meshes. Do not release the cached box or plane.

The 3D template is a complete example of this lifecycle: T switches between
the playground and a deterministic 1 km² Heightfield, C toggles culling,
Ctrl increases flight speed, and the HUD (or window title without a font)
reports loaded/visible chunks, draw and triangle counts, generation time and
upload time. See [`examples/minimal_3d/README.md`](../examples/minimal_3d/README.md)
for interaction and visual smoke steps.

## Repeatable checks and evidence

`motor_core_tests` checks the renderer-independent public behavior: sample
validation, geometry counts and winding, partial edge chunks, individual and
batch generation, bounds and matching world-space seams. The real OpenGL
`--smoke --no-font` path checks two terrain load/release cycles, submission
counts, culling and return to the playground. `--benchmark --no-font` replays
one deterministic camera path with culling disabled and enabled, compares
rendered pixels at four nonblank poses per area, and reports setup and frame
statistics. Results and machine details are recorded in
[`terrain-benchmark.md`](terrain-benchmark.md). These checks use synthetic
terrain and require no private assets.

The recorded public behavior checks include the initial failing build when
the Heightfield chunk API was absent, followed by passing checks for chunk
counts, edge dimensions, bounds, seams and individual-versus-batch results
([chunk verification](terrain-chunk-verification.md)). The filtered world
submission check likewise first failed to compile without `CBounds3D` and the
frustum overload, then passed with excluded, crossing, transformed and
unbounded entities ([visibility verification](3d-world-submission-verification.md)).
Custom Mesh validation and renderer integration checks are in
[`3d-meshes.md`](3d-meshes.md). For a repeatable visual seam check, upload a
synthetic 250 by 250-cell flat Heightfield, place its default-sized chunks at
their returned placements, then repeat with elevations increasing by row;
fly across each seam and look for gaps or slope/color discontinuities. The
same setup and expected edge sizes are in
[`terrain-chunk-verification.md`](terrain-chunk-verification.md#visual-smoke-procedure).
