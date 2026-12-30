# Keep terrain geometry in motor and landscape policy in the Game

Games that use a Heightfield need consistent triangle winding, matching
Terrain chunk borders and bounds for visibility checks. Repeating these
calculations in each Game makes it easy for adjacent chunks to disagree.

For [#22](https://github.com/abbecool/Spelmotor/issues/22), motor will
generate ordinary indexed Meshes, placements and bounds from a Heightfield.
Generation runs independently of the renderer so a Game can inspect and
colour geometry before upload. A Game can build one chunk or the full grid.

The Game owns source conversion, geographic placement, appearance and
decisions about which chunks to load, draw and release. This leaves the
Game responsible for coordinating resource lifetimes, while allowing a
fixed landscape to use the same geometry tools as a changing one.
Spelmotor demonstrations and tests use synthetic landscapes.
