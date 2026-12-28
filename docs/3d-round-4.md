# Round 4 · Public C++ API and terrain

Resume the grill-with-docs session here. Read the [agreed design](3d-support.md), [glossary](../GLOSSARY.md) and linked ADRs first. Q1–Q29 are settled. The proposals below are open. Answer yes to accept a recommendation or give alternatives by number. Record decisions as they settle, then continue the interview. Wait for shared agreement before filing the two issue sets or implementing features.

## How terrain fits the ECS

Imagine a grassy hill covering 64 × 64 meters. Sample the height every meter, including both edges. Each sample gives a vertex at (x, height, z). Connect neighboring vertices into two triangles per square. That gives 4,225 vertices and 8,192 triangles, all drawable as one custom mesh.

For a small hill, one entity with CTransform3D and CMesh can place the whole surface. CMesh references the mesh resource. The vertices live in buffers, so moving the hill changes one transform. A tree on the hill can be its own entity because it may need independent gameplay behavior.

For a large landscape, split the surface into chunks. Give each independently loaded or updated chunk an entity and mesh. Sample shared boundaries consistently to prevent cracks. Keep CPU height samples if gameplay needs ground queries. A height grid permits one height per horizontal position. Caves and overhangs require additional geometry or a different surface representation.

## Open decisions

### Q30 · Selecting 3D

Should the template explicitly select RenderDriver::OpenGL in EngineConfig and use game.renderer3D()?

**Recommendation — Yes.** Preserve SDL as the default. Expose a capability check and a clear error for unsupported access. Avoid silently replacing the selected driver.

### Q31 · Camera ownership

Should a Game be able to construct a Camera3D value and pass it directly to rendering without creating a camera entity?

**Recommendation — Yes.** Give it sensible perspective defaults, a position, orientation and lookAt operation. Let motor derive matrices and aspect ratio from the viewport. Keep spectator controls in the Game. An ECS camera can supply the same value later.

### Q32 · Input capture

Should clicking the window capture the mouse, with Escape or lost focus releasing it?

**Recommendation — Yes.** Let the Game request capture and read relative deltas. Keep absolute pointer events available for 2D menus. Clamp spectator pitch just short of vertical to avoid flipping.

### Q33 · Mesh resources

Should CMesh store a lightweight MeshHandle and let the renderer own uploaded geometry?

**Recommendation — Yes.** Follow the existing texture handle pattern. Let built-in shapes and Game-supplied indexed geometry share a drawing path. A hundred boxes can share one mesh while retaining individual transforms.

### Q34 · Appearance

Should an entity be able to change its tint or texture independently of its mesh?

**Recommendation — Yes.** Provide an optional CMaterial with an unlit default. Allow direct draws to use the same material description. Keep vertex colors and texture coordinates in geometry.

### Q35 · Drawing a world

Should the standard 3D presentation helper find drawable entities through an ECS view without requiring a manually maintained draw list?

**Recommendation — Yes.** Query CTransform3D and CMesh, apply optional materials, and allow explicit direct draws alongside the helper. Leave frame order to the Game.

### Q36 · Terrain granularity

Should terrain use one entity per independently managed surface, starting with a single mesh for a small map and chunks for larger worlds?

**Recommendation — Yes.** Keep individual samples as data. Split a surface when independent visibility, streaming or editing makes that useful.

### Q37 · Terrain ownership

Should the first terrain experiment generate a height grid in Game code using motor's custom mesh API?

**Recommendation — Yes.** Let motor handle upload and drawing. Keep height generation and map rules in the Game until another use case establishes what belongs in motor. Schedule the experiment after first playable.

### Q38 · First playable acceptance

Should the first ticket set require the spectator controls, depth-tested colored shapes, a 2D HUD and both runnable templates, with a separate check for the complete primitive and material selection?

**Recommendation — Yes.** Prove the loop with a plane and colored boxes first. Verify the remaining initial shapes, custom mesh and texture support separately so the starter stays small. Keep collisions, collectible audio, terrain and advanced features out of the first playable acceptance check.
