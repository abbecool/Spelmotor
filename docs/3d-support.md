# 3D support in motor

Rounds 1–3 are answered. [Continue with Round 4](3d-round-4.md). This is a design record. Implementation and GitHub issue creation are pending.

## Round 1 · Goals and delivery order (Q1–Q8)

Starting a 3D Game should be as easy as starting a 2D Game. Keep the existing moving sprite example as the basis for the 2D Game template and add a playable 3D Game template. Both should build in Spelmotor and be easy to copy into independent repositories that pin motor as a submodule.

Round 3 refined the original player idea. The first playable Game controls a free-flying camera and has no visible player. The Game should need no graphics API calls, shader code or manual matrix setup. Support first-person, third-person, top-down and isometric Games.

When the design is agreed, organize GitHub issues in two sets.

1. **First playable.** Include only work needed to run the spectator Game described below and preserve the 2D workflow.
2. **Follow-up work.** Start with simple collisions and the collectible with audio. Plan terrain early. Make model loading the first advanced feature, followed by lighting and then shadows.

Later work includes skeletal animation, 3D collision and physics, spatial audio and 3D debug rendering. Defer editor work. Support perspective and orthographic views across genres, leaving gameplay and camera controls to each Game.

Keep the engine's own math, rendering architecture and ECS integration. Evaluate specialized dependencies individually. Preserve Windows and Linux support and the game-owned loop established during the Heaven-Hell split.

Follow the [Heaven-Hell split decisions](https://github.com/abbecool/Heaven-Hell/blob/b101494fe49113029a95ff38b8ddc53c3d5b3b20/docs/EngineGameSplit.md) and [ADR 0001](adr/0001-mix-2d-and-3d-in-one-engine.md). Preserve full 2D compatibility, including SDL Renderer as default. A single Scene and ECS can mix 2D and 3D in one frame.

## Round 2 · Rendering and audio (Q9–Q10, Q16–Q18)

Use the [separate 3D interface](adr/0002-separate-3d-rendering-interface.md) for both direct primitive drawing and ECS-driven mesh rendering. Demonstrate ECS rendering in the 3D template. Clear color and depth at frame start, draw the 3D world, then draw 2D overlays and UI by default. The Game controls draw order and motor manages depth, blending and state transitions.

Reuse motor's existing non-spatial Audio API unchanged when adding the collectible after first playable.

## Round 2 · Math and components (Q11–Q15)

Follow the [3D world conventions](adr/0003-3d-world-conventions.md). Build motor's own math types incrementally, with tests independent of SDL and OpenGL. Start with Vec3 following Vec2 conventions. Add Vec4, Mat3, Mat4, Quaternion, Ray and AABB3D as needed. Store 3D rotations as quaternions and expose convenient Euler angle operations in degrees.

Pair CTransform, CVelocity, CCollider and CPhysicsBody with distinct 3D types using the 3D suffix as their systems arrive. Provide 2D aliases for the original types so existing and new spellings refer to the same ECS component. Use CMesh for 3D mesh presentation alongside CSprite for sprites.

## Round 3 · First playable Game (Q19–Q29)

### Camera and movement (Q19–Q23)

Use a first-person spectator camera. Capture relative mouse motion for looking around. Escape releases capture. W/S fly along the camera's forward/backward direction, including pitch. A/D strafe left/right. Space rises and Shift descends along world Y. Use elapsed time and normalize combined movement to avoid diagonal speed boosts. No visible avatar, follow camera, gravity or jumping.

### Geometry and materials (Q25–Q26)

The initial shape selection is a box (including a cube), plane, sphere, cylinder and cone. Allow custom indexed meshes from vertices and indices. Generate built-in geometry in motor and share it across entities. Defer capsules. Support solid color, vertex colors and textures with optional tint. Give cube faces distinct vertex colors so depth is readable before lighting arrives.

### Templates and HUD (Q28–Q29)

Keep the moving sprite and spectator examples in examples/minimal_2d/ and examples/minimal_3d/. Each gets a main.cpp, CMakeLists.txt, README.md and assets directory. Keep gameplay in one readable file with no mandatory scene manager, inheritance hierarchy or manifest. Draw controls and FPS over the 3D world with the existing text renderer. Add the collection count when the collectible arrives.

### Early follow-ups (Q24–Q25, Q27)

The spectator can fly through geometry in the first playable build. Follow up with reusable AABB3D overlap tests and Game-owned blocking against solid boxes. Defer general collision response and spatial partitioning. Then demonstrate a floating yellow sphere that disappears on contact, plays a sound and respawns elsewhere. The Game owns collection rules. Decide terrain representation early in [Round 4](3d-round-4.md). Terrain implementation is outside the first playable milestone.
