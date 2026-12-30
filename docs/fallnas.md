# Fållnäs — future independent Game

Fållnäs is a planned low-poly historical walking simulator for PC. It will
use motor from a separate repository. The public engine milestone
[#22](https://github.com/abbecool/Spelmotor/issues/22) ends with a synthetic
landscape. The work below belongs to the Game and can start once that
demonstration is usable; the motor-side API and synthetic template are now
documented in [`terrain-integration.md`](terrain-integration.md).

## First milestone — fly over the landscape

1. Start from the minimal 3D Game template and pin a verified motor revision.
   Keep source rasters, geographic metadata, meshes, previews and converted
   data in the private Game workspace. Use synthetic fixtures in Spelmotor.
2. Convert the original 1 m elevation raster offline. Preserve its vertical
   reference and record the sample origin in the Game. Map east to +X,
   elevation to +Y and south to +Z in metres. The existing 5 m mesh can
   serve as a visual reference. No runtime model importer is required.
3. Check orientation and scale on a 100 m square near the intended starting
   point. Expand to a 1 km square around Fållnäs 40. At 1 m spacing this
   requires 1,001 samples per side to span 1,000 cells. Check the crop
   against sample centres to avoid a half-cell shift.
4. Generate 100 Terrain chunks of 100 by 100 cells. Bake colours from
   elevation and slope using neighbouring samples across chunk borders.
   Upload each Mesh, retain the Heightfield and discard temporary geometry.
5. Fly the Spectator across the area. Verify recognizable landmarks,
   elevation, scale and continuous borders. Compare culling on and off along
   the same route at 1080p. Record timings and visible chunk counts before
   considering streaming or level of detail.

## Second milestone — walk on the ground

Use the retained Heightfield to investigate ground-height queries. Check
that the player's feet follow the rendered triangles on slopes, across cell
diagonals and at chunk boundaries. Decide how to handle the map edge, steep
ground and water before defining movement rules. The source water surface
gives no information about seabed depth.

Historical content and presentation remain Game decisions. Walking does not
commit motor to a physics system. Propose reusable engine work separately
when the Game establishes a concrete need.

See [ADR 0004](adr/0004-separate-terrain-geometry-from-game-content.md) for
the division of responsibilities.
