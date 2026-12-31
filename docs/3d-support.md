# 3D support in motor

Q1–Q57 are settled. [Round 4](3d-round-4.md) covers the public API and terrain. Round 5 defines the first playable milestone. Round 6 narrows the scope to additive work. See the [published specification](https://github.com/abbecool/Spelmotor/issues/1) and [implementation tickets](3d-first-playable.md).

## Round 1 · Goals and delivery order (Q1–Q8)

Starting a 3D Game should be as easy as starting a 2D Game. Keep the existing moving sprite example as the basis for the 2D Game template and add a playable 3D Game template. Both should build in Spelmotor and be easy to copy into independent repositories that pin motor as a submodule.

Round 3 refined the original player idea. The first playable Game controls a free-flying camera and has no visible player. Ordinary Games should need no graphics API calls, shader code or manual matrix setup. Support first-person, third-person, top-down and isometric Games.

When the design is agreed, organize GitHub issues in two sets.

1. **First playable.** Include only work needed to run the spectator Game described below and preserve the 2D workflow.
2. **Advanced.** All deferred work belongs here, including early additions such as collisions, the collectible with audio and the terrain experiment. Preserve the order of model loading, lighting and shadows. Defer detailed planning of this set.

Later work includes skeletal animation, 3D collision and physics, spatial audio and 3D debug rendering. Defer editor work. Support perspective and orthographic views across genres, leaving gameplay and camera controls to each Game.

Keep the engine's own math, rendering architecture and ECS integration. Evaluate specialized dependencies individually. Preserve Windows and Linux support and the game-owned loop established during the Heaven-Hell split.

Follow the [Heaven-Hell split decisions](https://github.com/abbecool/Heaven-Hell/blob/b101494fe49113029a95ff38b8ddc53c3d5b3b20/docs/EngineGameSplit.md) and [ADR 0001](adr/0001-mix-2d-and-3d-in-one-engine.md). Preserve full 2D compatibility, including SDL Renderer as default. A single Scene and ECS can mix 2D and 3D in one frame.

## Round 2 · Rendering and audio (Q9–Q10, Q16–Q18)

Use the [separate 3D interface](adr/0002-separate-3d-rendering-interface.md) for both direct primitive drawing and ECS-driven mesh rendering. Demonstrate ECS rendering in the 3D template. Clear color at frame start. Clear depth once, when the first 3D pass begins in an Engine frame, including when the 3D renderer is created after that frame began. Flush queued 2D draws before entering a 3D pass so the Game controls draw order; 2D-only frames keep their existing behavior. Later 3D passes in the same frame preserve depth so nearer geometry continues to occlude farther geometry. Draw 2D overlays and UI after 3D by default, while motor manages depth, blending and state transitions.

Reuse motor's existing non-spatial Audio API unchanged when adding the collectible after first playable.

## Round 2 · Math and components (Q11–Q15)

Follow the [3D world conventions](adr/0003-3d-world-conventions.md). Build motor's own math types incrementally, with tests independent of SDL and OpenGL. Start with Vec3 following Vec2 conventions. Add Vec4, Mat3, Mat4, Quaternion, Ray and AABB3D as needed. Store 3D rotations as quaternions and expose convenient Euler angle operations in degrees.

Pair CTransform, CVelocity, CCollider and CPhysicsBody with distinct 3D types using the 3D suffix as their systems arrive. Provide 2D aliases for the original types so existing and new spellings refer to the same ECS component. Use CMesh for 3D mesh presentation alongside CSprite for sprites.

## Round 3 · First playable Game (Q19–Q29)

### Camera and movement (Q19–Q23)

Use a first-person spectator camera. Capture relative mouse motion for looking around. Escape releases capture. W/S fly along the camera's forward/backward direction, including pitch. A/D strafe left/right. Space rises and Shift descends along world Y. Use elapsed time and normalize combined movement to avoid diagonal speed boosts. No visible avatar, follow camera, gravity or jumping.

### Geometry and materials (Q25–Q26)

First playable needs only a box (including a cube) and a plane. Generate shared geometry in motor. Use vertex colors to distinguish cube faces without lighting or a material component. Advanced includes spheres, cylinders, cones, custom indexed mesh submission, materials and tinted textures. Defer capsules.

### Templates and HUD (Q28–Q29)

Keep the moving sprite and spectator examples in examples/minimal_2d/ and examples/minimal_3d/. Each gets a main.cpp, CMakeLists.txt, README.md and assets directory. Keep gameplay in one readable file with no mandatory scene manager, inheritance hierarchy or manifest. Draw controls and FPS over the 3D world with the existing text renderer. Add the collection count when the collectible arrives.

### Advanced (Q24–Q25, Q27)

The spectator can fly through geometry in the first playable build. Later add reusable AABB3D overlap tests and Game-owned blocking against solid boxes. Defer general collision response and spatial partitioning. Then demonstrate a floating yellow sphere that disappears on contact, plays a sound and respawns elsewhere. The Game owns collection rules. [Round 4](3d-round-4.md) records the terrain decision.

## Round 5 · First playable implementation decisions

### Rendering and transforms (Q39–Q42)

Use one internal unlit 3D shader with vertex colors, indexed geometry and depth testing for the default mesh pipeline. Center both meshes at the origin. A unit cube measures one meter on each axis. A unit plane spans one meter along X and Z at Y = 0. Placing a unit cube at (0, 0.5, 0) rests it on that plane.

CTransform3D defaults to zero position, identity quaternion and unit scale. Support nonuniform scale. Defer parent-child transform propagation to Advanced.

Use floats, column-major matrix storage and column vectors. Compose the model matrix as translation × rotation × scale. Positive rotations follow the right-hand rule. Use degrees in public rotation helpers and radians for trigonometry. The identity quaternion is (0, 0, 0, 1) in XYZW order.

### Camera, timing and scene (Q43–Q46)

Start with perspective projection. Default to the origin, -Z forward, +Y up, 60° vertical field of view, 0.1 m near plane, 1,000 m far plane and automatic viewport aspect ratio. Allow overrides. Orthographic projection belongs to Advanced.

The template owns bindings, speed, sensitivity and pitch limits. Add Engine::deltaSeconds() measuring elapsed time between frame starts including frame limiting. Preserve existing timing and FPS behavior.

Use a solid background, a large plane and about ten static colored boxes. Vary their scale and elevate some as platforms. The spectator flies freely through them.

### Fonts and launching (Q47–Q48)

Support Heaven-Hell's named TrueType (.ttf) assets through the existing font loader. The 3D HUD uses the 2D text renderer. Keep font choice in the Game.

Keep MOTOR_BUILD_EXAMPLE and the motor_minimal_game target. Add motor_minimal_game_3d. Build both by default standalone and neither by default as a submodule. Provide separate selectable VS Code Windows launch configurations with matching pre-launch build tasks. Each builds its own target and launches with its assets available.

### Verification (Q49)

Automate Vec3, matrix, quaternion, camera, projection and ECS mesh discovery checks without a window. Run existing tests. Manually launch both templates, check spectator controls, depth, resizing and the 2D HUD over 3D. Build and smoke-test Heaven-Hell against the candidate motor revision.

## Round 6 · Additive scope and delivery (Q50–Q55)

Preserve the current 2D renderers, APIs, defaults, frame behavior and Game behavior. Add a separate opt-in OpenGL 3D renderer. Limit shared changes to the integration needed by the approved features. Avoid unrelated cleanup, file moves and changes to Heaven-Hell.

Use Heaven-Hell's TTF assets. Its HUD uses Minecraft.ttf and its grid labels use OCRAEXT.TTF. Reuse the existing font loader. No substitute font was requested.

Group new math and 3D rendering files under math/ and render3d/ in the public and private trees. Keep Components3D.hpp separate. Add an optional motor/Motor.hpp convenience header. Keep one motor library and make math available without SDL.

Plan one parent GitHub issue with small dependency-linked children suitable for Luna medium. Require TDD, parallel work where dependencies allow and a buildable engine after each issue. Verify Heaven-Hell against the candidate without updating its pin.

## Final decisions (Q56–Q57)

Use locally supplied Heaven-Hell fonts and document setup. Do not redistribute them. The HUD uses Minecraft.ttf.

Test public behavior through known math and projection results, transform outcomes, observable ECS submissions and input events. Use repeatable visual checks for rendering, build and launch checks for templates, and existing tests plus Heaven-Hell gameplay for compatibility.

## Phase 2 · Optional custom shader compilation

As a narrow OpenGL-specific exception to the backend-independent 3D interface, a Game may compile and release a GLSL program through `Renderer3D` when it selects the OpenGL driver. This API reports vertex, fragment and program-link diagnostics and owns the compiled program until release or renderer destruction. `draw(mesh, model, shader, parameters)` selects a custom program for that draw. The optional `ShaderParameters` values support `float`, `int`, `Vec3` and `Mat4` uniforms; the program may also declare `uView`, `uProjection` and `uModel` matrix uniforms, which motor fills when present. The ordinary draw overloads continue to use the built-in vertex-color/material pipeline. Ordinary Games still need no shader source or graphics API calls.

## Phase 3 · Directional shadow-depth diagnostics

The OpenGL `Renderer3D` provides an optional 4096 × 4096 directional depth
pass. A Game supplies a light view-projection matrix and draws caster Meshes
through the depth-only path. After ending that pass, it can draw a bounded
grayscale depth preview inside a normal 3D pass. The renderer restores the
previous framebuffer and viewport when the depth pass ends. This diagnostic
does not change the default unlit pipeline or the 2D renderer.

`Material3D::shadowsEnabled` separately opts a lit draw into sampling the last
completed directional depth pass. Shadowing suppresses only the direct
directional term and remains disabled by default. The Game submits relevant
receivers and casters—including off-camera casters—through that depth pass.
Shadow comparisons use a 3 × 3 percentage-closer filter and a receiver-angle
depth bias. The minimal 3D template refreshes its terrain depth map before
terrain color draws, regardless of whether the debug preview is visible. See
[`materials-3d.md`](materials-3d.md) and
[`shadow-casting-verification.md`](shadow-casting-verification.md) for the
material contract and synthetic coverage.
