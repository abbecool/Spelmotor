# First playable · Implementation tickets

[#1](https://github.com/abbecool/Spelmotor/issues/1) is the specification. Start with any unblocked ticket. Coordinate shared Window edits and CMake registrations across parallel work. Each child uses TDD and must keep existing builds green.

| Issue | Observable result | Blocked by |
|---|---|---|
| [#2](https://github.com/abbecool/Spelmotor/issues/2) | Support normalized 3D flight vectors with Vec3 | None |
| [#3](https://github.com/abbecool/Spelmotor/issues/3) | Capture and release relative mouse-look | None |
| [#4](https://github.com/abbecool/Spelmotor/issues/4) | Expose Space and Shift press and release events | None |
| [#5](https://github.com/abbecool/Spelmotor/issues/5) | Expose elapsed seconds between frame starts | None |
| [#6](https://github.com/abbecool/Spelmotor/issues/6) | Rotate Vec3 directions with quaternions | #2 |
| [#7](https://github.com/abbecool/Spelmotor/issues/7) | Translate and scale points with Mat4 | #2 |
| [#8](https://github.com/abbecool/Spelmotor/issues/8) | Place ECS entities with CTransform3D | #6, #7 |
| [#9](https://github.com/abbecool/Spelmotor/issues/9) | Project a perspective view with Camera3D | #6, #7 |
| [#10](https://github.com/abbecool/Spelmotor/issues/10) | Generate centered unit boxes and planes | #2 |
| [#11](https://github.com/abbecool/Spelmotor/issues/11) | Share a MeshHandle across ECS entities | None |
| [#12](https://github.com/abbecool/Spelmotor/issues/12) | Submit drawable ECS entities through a 3D view | #8, #11 |
| [#13](https://github.com/abbecool/Spelmotor/issues/13) | Open an opt-in 3D pass on the existing OpenGL context | None |
| [#14](https://github.com/abbecool/Spelmotor/issues/14) | Draw a colored box directly through Camera3D | #8, #9, #10, #11, #13 |
| [#15](https://github.com/abbecool/Spelmotor/issues/15) | Preserve depth ordering and the 2D overlay | #14 |
| [#16](https://github.com/abbecool/Spelmotor/issues/16) | Render an ECS plane and shared boxes with OpenGL | #12, #14 |
| [#17](https://github.com/abbecool/Spelmotor/issues/17) | Expose an optional Motor.hpp convenience header | #3, #4, #5, #16 |
| [#18](https://github.com/abbecool/Spelmotor/issues/18) | Build both Game templates and fly through the spectator Scene | #3, #4, #5, #15, #16 |
| [#19](https://github.com/abbecool/Spelmotor/issues/19) | Overlay spectator controls and FPS using local TrueType assets | #18 |
| [#20](https://github.com/abbecool/Spelmotor/issues/20) | Build and launch either Game template from VS Code | #18 |
| [#21](https://github.com/abbecool/Spelmotor/issues/21) | Verify both templates and Heaven-Hell compatibility | #17, #19, #20 |

GitHub tracks current status and native dependencies. The [design record](3d-support.md) captures the accepted scope.
