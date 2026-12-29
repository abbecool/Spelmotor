# Round 4 · Public C++ API and terrain

Decisions for the [3D roadmap](3d-support.md). Continue at Q39 with first playable questions only.

## First playable

- **Q30.** Only OpenGL needs 3D support. The template selects OpenGL explicitly, as Heaven-Hell already does for 2D. SDL Renderer remains motor's default.
- **Q31.** Allow a standalone Camera3D with position, orientation, perspective defaults and lookAt. Derive matrices and aspect ratio from the viewport. The Game owns movement.
- **Q32.** Click to capture relative mouse motion. Escape and focus loss release capture. Preserve absolute pointer input for menus. Clamp spectator pitch just short of vertical.
- **Q33.** CMesh holds a lightweight MeshHandle. The renderer owns uploaded geometry. Many boxes can share one mesh with separate transforms.
- **Q35.** The presentation helper discovers CTransform3D and CMesh through an ECS view. No manual draw list is required. Support direct drawing alongside the helper. The Game controls frame order.
- **Q38.** Run both standalone templates. Verify spectator controls, colored boxes and a plane, depth testing, the 2D controls and FPS overlay, and existing 2D behavior. Draw overlapping opaque boxes in both orders. The closer surface must remain visible in either order. The HUD must remain visible over both. Verify the remaining primitives, custom meshes and textures separately after first playable.

## Advanced

- **Q34.** Defer CMaterial. Later allow optional unlit materials and independent textures and tints using shared geometry. Support the same material description for direct drawing.
- **Q36.** Use one entity per independently managed terrain surface. A 64 × 64 meter grid sampled every meter has 4,225 vertices and 8,192 triangles and can fit in one entity with CTransform3D and CMesh. For larger landscapes, use one entity per chunk. Keep shared edge samples consistent. Store vertices as mesh data and retain CPU heights when needed for queries.
- **Q37.** After first playable, generate a height grid in Game code and use motor's custom mesh API for upload and drawing. Keep map rules in the Game. Height grids support one height per horizontal position. Overhangs require additional geometry or a different representation.
