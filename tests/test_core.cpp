#include <motor/Camera2D.hpp>
#include <motor/Camera3D.hpp>
#include <motor/Components3D.hpp>
#include <motor/CharacterPhysics3D.hpp>
#include <motor/CharacterMovement3D.hpp>
#include <motor/Components.hpp>
#include <motor/ECS.hpp>
#include <motor/RandomArray.hpp>
#include <motor/Vec2.hpp>
#include <motor/math/Vec3.hpp>
#include <motor/math/Quaternion.hpp>
#include <motor/math/Mat4.hpp>
#include <motor/render3d/Geometry3D.hpp>
#include <motor/render3d/ShadowCoverage3D.hpp>
#include <motor/render3d/WorldSubmission3D.hpp>
#include <motor/ViewFrustum3D.hpp>
#include "../examples/minimal_3d/Spectator.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <vector>

namespace
{
void require(bool condition, const char* message)
{
    if (!condition)
    {
        throw std::runtime_error(message);
    }
}

void testCameraView()
{
    motor::Camera2D camera;
    camera.setPosition({70, 50});
    camera.move({10, -5});
    camera.setZoom(1);
    const auto view = camera.view(3, {640, 360});
    require(view.worldToScreenX(90) == 340 && view.worldToScreenY(50) == 190,
            "camera movement and zoom must project around the screen center");
}

void testShake()
{
    motor::Camera2D camera;
    camera.setPosition({30, 40});
    std::srand(42);
    camera.startShake(2, 144);
    bool moved = false;
    for (int i = 0; i < 8; ++i)
    {
        camera.tick();
        const auto view = camera.view(1, {640, 360});
        require(view.cameraX == camera.position().x &&
                    view.cameraY == camera.position().y &&
                    std::abs(view.cameraX - 30) <= 2 &&
                    std::abs(view.cameraY - 40) <= 2,
                "projection must use a bounded shake offset");
        moved = moved || view.cameraX != 30 || view.cameraY != 40;
    }
    require(moved, "shake never moved the projected view");
    camera.move({5, 0});
    camera.tick();
    require(camera.position() == motor::Vec2{35, 40}, "shake left a residual offset");
}

void testPan()
{
    motor::Camera2D camera;
    camera.setPosition({10, 20});
    camera.startPan({85, 20}, 3000, 32);
    camera.tick();
    require(camera.position() == motor::Vec2{60, 20}, "unexpected outbound speed");
    camera.tick();
    require(camera.position() == motor::Vec2{85, 20}, "pan overshot its target");
    camera.tick();
    camera.tick();
    require(camera.position() == motor::Vec2{85, 20}, "pan did not hold");
    camera.tick();
    camera.tick();
    require(!camera.panning() && camera.position() == motor::Vec2{10, 20},
            "pan did not return to its start");
}

void testSubpixelPan()
{
    motor::Camera2D camera;
    const motor::Vec2 start{4096, 0};
    const motor::Vec2 target{4096.001f, 0};
    camera.setPosition(start);
    camera.startPan(target, 0.01f, 16);
    // Each step is smaller than half a float spacing at this position.
    for (int i = 0; i < 6; ++i)
    {
        camera.tick();
    }
    require(camera.position() == target, "slow pan stalled before its target");
    for (int i = 0; i < 6; ++i)
    {
        camera.tick();
    }
    require(camera.panning(), "rounded position ended the return early");
    camera.tick();
    require(!camera.panning() && camera.position() == start,
            "slow pan did not complete exactly");
}

void testVec2()
{
    const motor::Vec2 direction{3.0f, 4.0f};
    const motor::Vec2 normalized = direction.norm();
    require(std::fabs(normalized.x - 0.6f) < 0.0001f &&
                std::fabs(normalized.y - 0.8f) < 0.0001f,
            "Vec2 normalization did not preserve direction");
}

void testVec3()
{
    const motor::Vec3 zero;
    require(zero.x == 0.0f && zero.y == 0.0f && zero.z == 0.0f,
            "Vec3 must default to zero");

    const motor::Vec3 direction{3.0f, 4.0f, 0.0f};
    require(direction.length() == 5.0f, "Vec3 length must use all components");
    const motor::Vec3 normalized = direction.norm();
    require(std::fabs(normalized.x - 0.6f) < 0.0001f &&
                std::fabs(normalized.y - 0.8f) < 0.0001f && normalized.z == 0.0f,
            "Vec3 normalization did not preserve direction");

    const motor::Vec3 right{1.0f, 0.0f, 0.0f};
    const motor::Vec3 up{0.0f, 1.0f, 0.0f};
    const motor::Vec3 forward = right.cross(up);
    require(forward.x == 0.0f && forward.y == 0.0f && forward.z == 1.0f,
            "right cross up must point toward positive Z");
    require(right.dot(up) == 0.0f, "perpendicular Vec3 dot product must be zero");

    const motor::Vec3 combined = right + up * 2.0f - forward;
    require(combined.x == 1.0f && combined.y == 2.0f && combined.z == -1.0f,
            "Vec3 arithmetic produced unexpected components");
    const motor::Vec3 quotient = motor::Vec3{12.0f, 18.0f, 28.0f} /
                                 motor::Vec3{3.0f, 6.0f, 7.0f};
    require(quotient == motor::Vec3{4.0f, 3.0f, 4.0f},
            "Vec3 division must divide each component independently");
    const motor::Vec3 zeroNormalized = zero.norm();
    require(std::isfinite(zeroNormalized.x) && std::isfinite(zeroNormalized.y) &&
                std::isfinite(zeroNormalized.z) && zeroNormalized.length() == 0.0f,
            "normalizing zero Vec3 must stay finite");
}

void testQuaternionRotation()
{
    const motor::Quaternion identity;
    const motor::Vec3 forward{0.0f, 0.0f, -1.0f};
    require(identity.rotate(forward) == forward,
            "identity quaternion must preserve a direction");

    const auto quarterTurn = motor::Quaternion::fromAxisAngleDegrees(
        {0.0f, 1.0f, 0.0f}, 90.0f);
    const auto turned = quarterTurn.rotate(forward);
    require(std::fabs(turned.x + 1.0f) < 0.0001f &&
                std::fabs(turned.y) < 0.0001f && std::fabs(turned.z) < 0.0001f,
            "positive 90 degree Y rotation must turn -Z toward -X");

    const auto scaled = motor::Quaternion{0.0f, 2.0f, 0.0f, 2.0f};
    require(std::fabs(scaled.rotate(forward).x + 1.0f) < 0.0001f,
            "rotation must normalize its quaternion");
    const auto restored = (quarterTurn * quarterTurn.inverse()).rotate(forward);
    require(std::fabs(restored.x) < 0.0001f && std::fabs(restored.y) < 0.0001f &&
                std::fabs(restored.z + 1.0f) < 0.0001f,
            "a rotation followed by its inverse must restore the direction");
}

void testMat4()
{
    const motor::Vec3 point{1.0f, 1.0f, 1.0f};
    require(motor::Mat4::identity().transformPoint(point) == point,
            "identity Mat4 must preserve points");

    const motor::Mat4 translation = motor::Mat4::translation({5.0f, 0.0f, 0.0f});
    require(translation.transformPoint(point) == motor::Vec3{6.0f, 1.0f, 1.0f} &&
                translation.transformDirection(point) == point,
            "translation Mat4 must move points but preserve directions");

    const motor::Mat4 model = motor::Mat4::translation({5.0f, 0.0f, 0.0f}) *
                              motor::Mat4::scale({2.0f, 3.0f, 4.0f});
    require(model.transformPoint(point) == motor::Vec3{7.0f, 3.0f, 4.0f},
            "Mat4 multiplication must apply scale before translation");
}

void testTransform3D()
{
    motor::CTransform3D transform;
    const motor::Vec3 point{1.0f, -3.0f, 2.0f};
    require(transform.modelMatrix().transformPoint(point) == point,
            "default CTransform3D must preserve points");

    transform.position = {1.0f, 0.0f, 0.0f};
    transform.rotation = motor::Quaternion::fromAxisAngleDegrees(
        {0.0f, 1.0f, 0.0f}, 90.0f);
    transform.scale = {2.0f, 1.0f, 1.0f};
    const auto placed = transform.modelMatrix().transformPoint({1.0f, 0.0f, 0.0f});
    require(std::fabs(placed.x - 1.0f) < 0.0001f &&
                std::fabs(placed.y) < 0.0001f &&
                std::fabs(placed.z + 2.0f) < 0.0001f,
            "CTransform3D must scale, rotate, then translate points");

    motor::ECS<> world;
    const auto entity = world.addEntity();
    world.addComponent<motor::CTransform>(entity, motor::Vec2{12.0f, 34.0f});
    world.addComponent<motor::CTransform3D>(entity, transform);
    require(world.getComponent<motor::CTransform>(entity).pos == motor::Vec2{12.0f, 34.0f} &&
                world.getComponent<motor::CTransform3D>(entity).modelMatrix()
                        .transformPoint({1.0f, 0.0f, 0.0f}) == placed,
            "2D and 3D transforms must coexist independently on an entity");
}

void testCamera3DProjection()
{
    motor::Camera3D camera;
    const auto defaultView = camera.viewMatrix();
    require(defaultView.transformPoint({0.0f, 0.0f, -2.0f}) ==
                motor::Vec3{0.0f, 0.0f, -2.0f},
            "default Camera3D must face negative Z from the origin");

    const auto projection = camera.projectionMatrix(2.0f);
    require(std::fabs(projection(1, 1) - 1.7320508f) < 0.0001f &&
                std::fabs(projection(0, 0) - 0.8660254f) < 0.0001f,
            "default Camera3D perspective must use a 60 degree vertical field of view and aspect");
    const auto nearPoint = projection.transformPoint({0.0f, 0.0f, -0.1f});
    const auto farPoint = projection.transformPoint({0.0f, 0.0f, -1000.0f});
    require(std::fabs(nearPoint.z + 1.0f) < 0.0001f &&
                std::fabs(farPoint.z - 1.0f) < 0.0001f,
            "default Camera3D clipping planes must map to OpenGL depth bounds");

    camera.setPosition({1.0f, 2.0f, 3.0f});
    camera.lookAt({3.0f, 2.0f, 3.0f});
    const auto view = camera.viewMatrix();
    const auto targetInView = view.transformPoint({3.0f, 2.0f, 3.0f});
    require(std::fabs(targetInView.x) < 0.0001f &&
                std::fabs(targetInView.y) < 0.0001f &&
                std::fabs(targetInView.z + 2.0f) < 0.0001f,
            "lookAt target must project straight ahead");
    const auto targetInClip = (camera.projectionMatrix(1.0f) * view)
                                  .transformPoint({3.0f, 2.0f, 3.0f});
    require(std::fabs(targetInClip.x) < 0.0001f &&
                std::fabs(targetInClip.y) < 0.0001f,
            "a point straight ahead must project to screen center");

    const auto wide = camera.projectionMatrix(2.0f);
    const auto tall = camera.projectionMatrix(0.5f);
    require(std::fabs(wide(0, 0) * 2.0f - tall(0, 0) * 0.5f) < 0.0001f &&
                wide(1, 1) == tall(1, 1),
            "viewport aspect must change horizontal scale while preserving vertical scale");
    const auto minimized = camera.projectionMatrix(0.0f);
    require(minimized(0, 0) == 1.0f && minimized(1, 1) == 1.0f,
            "zero viewport aspect must return a safe identity projection");
    const auto viewport = camera.projectionMatrix(1280, 720);
    require(std::fabs(viewport(0, 0) * (1280.0f / 720.0f) - viewport(1, 1)) <
                0.0001f,
            "viewport projection must derive aspect from actual pixel dimensions");
    const auto resized = camera.projectionMatrix(720, 1280);
    require(std::fabs(resized(0, 0) * (720.0f / 1280.0f) - resized(1, 1)) <
                0.0001f && resized(0, 0) > viewport(0, 0),
            "resizing the viewport must update horizontal projection scale");
    require(camera.projectionMatrix(0, 720)(0, 0) == 1.0f &&
                camera.projectionMatrix(1280, 0)(1, 1) == 1.0f,
            "zero viewport width or height must return a safe identity projection");

    camera.setPerspective(90.0f, 1.0f, 10.0f);
    const auto overridden = camera.projectionMatrix(1.0f);
    require(std::fabs(overridden(1, 1) - 1.0f) < 0.0001f &&
                std::fabs(overridden.transformPoint({0.0f, 0.0f, -1.0f}).z + 1.0f) <
                    0.0001f &&
                std::fabs(overridden.transformPoint({0.0f, 0.0f, -10.0f}).z - 1.0f) <
                    0.0001f,
            "Camera3D perspective settings must override field of view and clipping");

    camera.setPosition({4.0f, -2.0f, 7.0f});
    const auto translatedView = camera.viewMatrix();
    const auto translatedOrigin = translatedView.transformPoint({4.0f, -2.0f, 7.0f});
    require(std::fabs(translatedOrigin.x) < 0.0001f &&
                std::fabs(translatedOrigin.y) < 0.0001f &&
                std::fabs(translatedOrigin.z) < 0.0001f,
            "camera view must translate its position to the origin");

    camera.setPosition({0.0f, 0.0f, 0.0f});
    camera.setOrientation(motor::Quaternion::fromAxisAngleDegrees(
        {0.0f, 1.0f, 0.0f}, 90.0f));
    const auto orientedView = camera.viewMatrix();
    const auto forwardPoint = orientedView.transformPoint({-2.0f, 0.0f, 0.0f});
    require(std::fabs(forwardPoint.x) < 0.0001f &&
                std::fabs(forwardPoint.y) < 0.0001f &&
                std::fabs(forwardPoint.z + 2.0f) < 0.0001f,
            "camera view must rotate by the inverse explicit orientation");
}

void testDirectionalShadowCoverage()
{
    const motor::DirectionalShadowCoverage3D coverage;
    require(coverage.mapResolution() == 4096,
            "directional shadow coverage must match the 4096-square depth target");
    require(std::abs(coverage.worldExtent() - 300.0f) < 0.001f,
            "directional shadow coverage must span 300 metres");

    constexpr motor::Vec3 lightDirection{0.0f, 1.0f, 0.0f};
    const auto origin = coverage.lightViewProjection({0.0f, 0.0f, 0.0f},
                                                      lightDirection);
    const float texel = coverage.texelWorldSize();
    const auto withinTexel = coverage.lightViewProjection(
        {texel * 0.49f, 0.0f, 0.0f}, lightDirection);
    require(origin.elements == withinTexel.elements,
            "shadow projection must remain stable below one map texel");

    const auto acrossTexel = coverage.lightViewProjection(
        {texel * 0.51f, 0.0f, 0.0f}, lightDirection);
    require(origin.elements != acrossTexel.elements,
            "shadow projection must move when the viewer crosses a map texel");
    require(std::abs(std::abs(origin(0, 3) - acrossTexel(0, 3)) -
                     2.0f / static_cast<float>(coverage.mapResolution())) < 0.00001f,
            "shadow projection translation must advance by one texel at a time");

    const auto higher = coverage.lightViewProjection(
        {0.0f, 10.0f, 0.0f}, lightDirection);
    require(origin(2, 3) != higher(2, 3),
            "changing viewer altitude must move shadow depth coverage");
    require(coverage.lightViewProjection({0.0f, 0.0f, 0.0f},
                                         {0.0f, 1.0f, 0.0f}).elements ==
                origin.elements,
            "the same viewer and light direction must yield a stable shadow matrix");
}

void testViewFrustum3D()
{
    motor::Camera3D camera;
    camera.setPerspective(90.0f, 1.0f, 10.0f);
    const motor::ViewFrustum3D square(camera, 100, 100);
    const auto box = [](motor::Vec3 center, motor::Vec3 halfSize) {
        return motor::AABB3D{center - halfSize, center + halfSize};
    };
    require(square.intersects(box({0.0f, 0.0f, -5.0f}, {0.5f, 0.5f, 0.5f})),
            "a box inside the camera frustum must be visible");
    require(!square.intersects(box({-8.0f, 0.0f, -5.0f}, {0.5f, 0.5f, 0.5f})) &&
                !square.intersects(box({8.0f, 0.0f, -5.0f}, {0.5f, 0.5f, 0.5f})) &&
                !square.intersects(box({0.0f, -8.0f, -5.0f}, {0.5f, 0.5f, 0.5f})) &&
                !square.intersects(box({0.0f, 8.0f, -5.0f}, {0.5f, 0.5f, 0.5f})) &&
                !square.intersects(box({0.0f, 0.0f, -0.5f}, {0.1f, 0.1f, 0.1f})) &&
                !square.intersects(box({0.0f, 0.0f, -12.0f}, {0.5f, 0.5f, 0.5f})),
            "boxes wholly outside each of the six frustum planes must be invisible");
    require(square.intersects(box({0.0f, 0.0f, -1.0f}, {0.1f, 0.1f, 0.1f})) &&
                square.intersects(box({0.0f, 0.0f, -10.0f}, {0.1f, 0.1f, 0.1f})) &&
                square.intersects(box({0.0f, 0.0f, 0.0f}, {20.0f, 20.0f, 20.0f})) &&
                square.intersects(box({-1.0f, 0.0f, -1.0f}, {0.0f, 0.0f, 0.0f})) &&
                square.intersects(box({1.0f, 0.0f, -1.0f}, {0.0f, 0.0f, 0.0f})) &&
                square.intersects(box({0.0f, -1.0f, -1.0f}, {0.0f, 0.0f, 0.0f})) &&
                square.intersects(box({0.0f, 1.0f, -1.0f}, {0.0f, 0.0f, 0.0f})) &&
                square.intersects(box({0.0f, 0.0f, -1.0f}, {0.0f, 0.0f, 0.0f})) &&
                square.intersects(box({0.0f, 0.0f, -10.0f}, {0.0f, 0.0f, 0.0f})),
            "touching and enclosing boxes must remain visible");

    const motor::ViewFrustum3D wide(camera, 200, 100);
    const motor::ViewFrustum3D tall(camera, 100, 200);
    const auto offsetBox = box({4.0f, 0.0f, -5.0f}, {0.2f, 0.2f, 0.2f});
    require(wide.intersects(offsetBox) && !tall.intersects(offsetBox),
            "frustum visibility must use the current viewport aspect ratio");

    motor::Camera3D longCamera;
    longCamera.setPerspective(60.0f, 0.1f, 2000.0f);
    const motor::ViewFrustum3D longFrustum(longCamera, 1920, 1080);
    require(longFrustum.intersects(box({0.0f, 0.0f, -1999.9f},
                                       {0.1f, 0.1f, 0.1f})),
            "far-plane checks must retain boxes immediately before a long camera far plane");

    motor::CTransform3D transform;
    transform.position = {3.0f, 0.0f, -5.0f};
    transform.rotation = motor::Quaternion::fromAxisAngleDegrees(
        {0.0f, 1.0f, 0.0f}, 45.0f);
    transform.scale = {2.0f, 1.0f, 0.5f};
    const auto transformed = motor::AABB3D{{-1.0f, -1.0f, -1.0f},
                                           {1.0f, 1.0f, 1.0f}}.transformed(transform);
    require(transformed.minimum.x < 1.3f && transformed.maximum.x > 4.7f &&
                transformed.minimum.z < -6.7f && transformed.maximum.z > -3.3f &&
                wide.intersects({{-1.0f, -1.0f, -1.0f}, {1.0f, 1.0f, 1.0f}}, transform),
            "rotated nonuniformly scaled boxes must produce conservative world bounds");
}

void testHeightfieldGeometry()
{
    const motor::Heightfield flat{2, 2, {0.0f, 0.0f, 0.0f, 0.0f}, 2.0f};
    const auto geometry = motor::makeHeightfieldGeometry(flat);
    require(geometry.vertices.size() == 4 && geometry.indices.size() == 6,
            "a 2 by 2 Heightfield must create four shared vertices and two triangles");
    require(geometry.vertices[0].position == motor::Vec3{0.0f, 0.0f, 0.0f} &&
                geometry.vertices[1].position == motor::Vec3{2.0f, 0.0f, 0.0f} &&
                geometry.vertices[2].position == motor::Vec3{0.0f, 0.0f, 2.0f},
            "Heightfield samples must start at XZ zero and advance columns X and rows Z");
    require(geometry.indices == std::vector<std::uint32_t>{0, 2, 3, 0, 3, 1},
            "Heightfield cells must use the consistent upward diagonal");
    for (const auto& vertex : geometry.vertices)
    {
        require(vertex.color.r == 255 && vertex.color.g == 255 &&
                    vertex.color.b == 255 && vertex.color.a == 255,
                "Heightfield vertices must start white for Game colouring");
    }

    const motor::Heightfield rectangular{3, 2, {0.0f, 1.0f, 2.0f, 3.0f, 4.0f, 5.0f}, 1.5f};
    const auto rectangleGeometry = motor::makeHeightfieldGeometry(rectangular);
    require(rectangleGeometry.vertices.size() == 6 && rectangleGeometry.indices.size() == 12 &&
                rectangleGeometry.vertices[5].position == motor::Vec3{3.0f, 5.0f, 1.5f},
            "rectangular Heightfields must retain row-major sample positions and cell counts");

    const motor::Heightfield slope{2, 2, {1.0f, 2.0f, 3.0f, 4.0f}, 0.5f};
    const auto sloped = motor::makeHeightfieldGeometry(slope);
    require(sloped.vertices[3].position == motor::Vec3{0.5f, 4.0f, 0.5f} &&
                slope.elevations == std::vector<float>{1.0f, 2.0f, 3.0f, 4.0f},
            "Heightfield geometry must preserve elevations and source samples");
    for (std::size_t triangle = 0; triangle < sloped.indices.size(); triangle += 3)
    {
        const auto& a = sloped.vertices[sloped.indices[triangle]].position;
        const auto& b = sloped.vertices[sloped.indices[triangle + 1]].position;
        const auto& c = sloped.vertices[sloped.indices[triangle + 2]].position;
        require((b - a).cross(c - a).y > 0.0f,
                "Heightfield triangles must face upward on a slope");
    }

    const auto rejects = [](motor::Heightfield field) {
        try { (void)motor::makeHeightfieldGeometry(field); }
        catch (const std::invalid_argument&) { return true; }
        catch (const std::length_error&) { return true; }
        return false;
    };
    require(rejects({1, 2, {0.0f, 0.0f}, 1.0f}),
            "Heightfield must reject fewer than two samples per axis");
    require(rejects({2, 2, {0.0f, 0.0f, 0.0f}, 1.0f}),
            "Heightfield must reject a sample count mismatch");
    require(rejects({2, 2, {0.0f, 0.0f, 0.0f, 0.0f}, 0.0f}),
            "Heightfield must reject non-positive spacing");
    require(rejects({3, 2, {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f},
                     std::numeric_limits<float>::max()}),
            "Heightfield must reject positions that overflow finite coordinates");
    require(rejects({2, 2, {0.0f, 0.0f, std::numeric_limits<float>::infinity(), 0.0f}, 1.0f}),
            "Heightfield must reject non-finite elevations");
    require(rejects({std::numeric_limits<std::size_t>::max(), 2, {}, 1.0f}),
            "Heightfield must reject sample dimension overflow");
}

void testHeightfieldGroundQuery()
{
    // The four corners are deliberately non-coplanar. The mesh diagonal runs
    // from upper-left to lower-right, so either half has a distinct height.
    const motor::Heightfield field{3, 3,
        {0.0f, 4.0f, 1.0f,
         2.0f, 10.0f, 7.0f,
         5.0f, 3.0f, 12.0f}, 2.0f};
    const motor::Vec3 placement{10.0f, 3.0f, -6.0f};
    const auto query = [&](float x, float z) {
        return motor::heightfieldGroundHeight(field, x, z, placement);
    };
    const auto meshHeight = [&](const motor::Geometry3D& geometry, float x, float z,
                                motor::Vec3 meshPlacement) {
        for (std::size_t index = 0; index < geometry.indices.size(); index += 3)
        {
            const auto worldVertex = [&](std::size_t corner) {
                return geometry.vertices[geometry.indices[index + corner]].position + meshPlacement;
            };
            const auto a = worldVertex(0);
            const auto b = worldVertex(1);
            const auto c = worldVertex(2);
            const float denominator = (b.z - c.z) * (a.x - c.x) +
                                      (c.x - b.x) * (a.z - c.z);
            const float weightA = ((b.z - c.z) * (x - c.x) +
                                   (c.x - b.x) * (z - c.z)) / denominator;
            const float weightB = ((c.z - a.z) * (x - c.x) +
                                   (a.x - c.x) * (z - c.z)) / denominator;
            const float weightC = 1.0f - weightA - weightB;
            if (weightA >= -1e-5f && weightB >= -1e-5f && weightC >= -1e-5f)
                return std::optional<float>{weightA * a.y + weightB * b.y + weightC * c.y};
        }
        return std::optional<float>{};
    };
    const auto geometry = motor::makeHeightfieldGeometry(field);
    require(query(11.0f, -5.0f).has_value(),
            "ground query must accept positions inside a placed Heightfield");
    require(query(10.5f, -4.5f).value() == 6.5f,
            "ground query must interpolate the first triangle using its rendered vertices");
    require(query(11.5f, -5.5f).value() == 7.5f,
            "ground query must interpolate the other triangle using its rendered vertices");
    require(query(11.0f, -5.0f).value() == 8.0f &&
                query(12.0f, -4.0f).value() == 13.0f,
            "ground query must follow the shared diagonal and include outer sample corners");
    require(!query(9.999f, -5.0f).has_value() &&
                !query(14.001f, -5.0f).has_value() &&
                !query(11.0f, -6.001f).has_value() &&
                !query(11.0f, -1.999f).has_value(),
            "ground query must report positions outside any Heightfield edge");

    const std::vector<motor::Vec3> samplePoints{
        {10.5f, 0.0f, -4.5f}, {11.5f, 0.0f, -5.5f}, {11.0f, 0.0f, -5.0f},
        {12.5f, 0.0f, -4.5f}, {12.5f, 0.0f, -5.5f}, {12.0f, 0.0f, -5.0f},
        {12.0f, 0.0f, -4.0f}, {14.0f, 0.0f, -2.0f}, {10.0f, 0.0f, -6.0f}};
    const auto chunks = motor::makeHeightfieldChunks(field, 1);
    for (const auto& point : samplePoints)
    {
        const auto actual = motor::heightfieldGroundHeight(field, point.x, point.z, placement);
        const auto rendered = meshHeight(geometry, point.x, point.z, placement);
        require(actual && rendered && std::abs(*actual - *rendered) < 1e-5f,
                "ground query must match generated triangles on both halves, diagonals, seams and corners");
    }

    const auto seamHeight = motor::heightfieldGroundHeight(field, 12.0f, -5.0f, placement);
    const auto leftChunkHeight = meshHeight(chunks[0].geometry, 12.0f, -5.0f,
                                            placement + chunks[0].placement);
    const auto rightChunkHeight = meshHeight(chunks[1].geometry, 12.0f, -5.0f,
                                             placement + chunks[1].placement);
    require(chunks.size() == 4 && seamHeight && leftChunkHeight && rightChunkHeight &&
                *seamHeight == *leftChunkHeight && *seamHeight == *rightChunkHeight &&
                *seamHeight == 10.0f,
            "ground query must match both rendered chunk edges at the seam");
    require(query(14.0f, -2.0f).value() == 15.0f,
            "ground query must include the far outer corner");
}

void testHeightfieldGroundFaceQuery()
{
    const auto query = [](const motor::Heightfield& field, float x, float z) {
        return motor::heightfieldGroundFace(field, x, z);
    };
    const motor::Heightfield flat{2, 2, {0.0f, 0.0f, 0.0f, 0.0f}, 2.0f};
    const auto flatFace = query(flat, 1.0f, 1.0f);
    require(flatFace && flatFace->normal == motor::Vec3{0.0f, 1.0f, 0.0f} &&
                flatFace->inclinationRadians == 0.0f,
            "horizontal terrain face must report an upward unit normal and zero inclination");

    // One meter of physical rise over two meters horizontally is a 26.565 degree slope.
    const motor::Heightfield risingX{2, 2, {0.0f, 1.0f, 0.0f, 1.0f}, 2.0f};
    const auto risingFace = query(risingX, 1.5f, 0.5f);
    const float expectedComponent = 1.0f / std::sqrt(5.0f);
    require(risingFace && std::abs(risingFace->normal.x + expectedComponent) < 1e-5f &&
                std::abs(risingFace->normal.y - 2.0f * expectedComponent) < 1e-5f &&
                std::abs(risingFace->normal.z) < 1e-5f &&
                std::abs(risingFace->inclinationRadians - std::atan(0.5f)) < 1e-5f,
            "face normal and inclination must use physical Heightfield spacing");

    const motor::Heightfield fallingX{2, 2, {1.0f, 0.0f, 1.0f, 0.0f}, 2.0f};
    const auto fallingFace = query(fallingX, 0.5f, 0.5f);
    require(fallingFace && fallingFace->normal.x > 0.0f && fallingFace->normal.y > 0.0f &&
                std::abs(fallingFace->inclinationRadians - std::atan(0.5f)) < 1e-5f,
            "opposing terrain faces must retain upward winding and opposite horizontal normals");

    const motor::Heightfield diagonal{2, 2, {0.0f, 1.0f, 2.0f, 4.0f}, 1.0f};
    const auto onDiagonal = query(diagonal, 0.5f, 0.5f);
    const auto onOuterEdge = query(diagonal, 1.0f, 0.25f);
    require(onDiagonal && onOuterEdge && onDiagonal->normal.y > 0.0f &&
                std::abs(onDiagonal->normal.x + 2.0f / 3.0f) < 1e-5f &&
                std::abs(onDiagonal->normal.z + 2.0f / 3.0f) < 1e-5f &&
                std::abs(onDiagonal->normal.length() - 1.0f) < 1e-5f &&
                onOuterEdge->normal.y > 0.0f && !query(diagonal, 1.001f, 0.5f) &&
                !query(diagonal, 0.5f, -0.001f),
            "face query must select the rendered triangle on diagonals and edges and reject outside points");
}

void testHeightfieldChunks()
{
    std::vector<float> elevations(101 * 101, 0.0f);
    const motor::Heightfield field{101, 101, elevations, 1.0f};
    const auto chunks = motor::makeHeightfieldChunks(field);
    require(chunks.size() == 1 && chunks[0].geometry.vertices.size() == 10201 &&
                chunks[0].geometry.indices.size() == 60000,
            "a 100 cell square must produce one chunk with 10,201 vertices and 20,000 triangles");
    require(chunks[0].placement == motor::Vec3{0.0f, 0.0f, 0.0f} &&
                chunks[0].bounds.minimum == motor::Vec3{0.0f, 0.0f, 0.0f} &&
                chunks[0].bounds.maximum == motor::Vec3{100.0f, 0.0f, 100.0f},
            "a flat chunk must report its origin placement and tight local bounds");

    elevations.assign(251 * 251, 0.0f);
    const motor::Heightfield larger{251, 251, elevations, 1.0f};
    const auto nineChunks = motor::makeHeightfieldChunks(larger);
    require(nineChunks.size() == 9,
            "a 250 cell square with default 100 cell chunks must produce nine chunks");
    const auto selected = motor::makeHeightfieldChunk(larger, 2, 1);
    require(selected.placement == motor::Vec3{200.0f, 0.0f, 100.0f} &&
                selected.geometry.vertices.size() == 5151 &&
                selected.bounds.maximum == motor::Vec3{50.0f, 0.0f, 100.0f},
            "an edge chunk must preserve partial dimensions, relative placement and tight bounds");
    const auto& selectedFromBatch = nineChunks[5];
    require(selected.geometry.indices == selectedFromBatch.geometry.indices &&
                selected.geometry.vertices.size() == selectedFromBatch.geometry.vertices.size() &&
                selected.geometry.vertices.back().position ==
                    selectedFromBatch.geometry.vertices.back().position &&
                selected.placement == selectedFromBatch.placement &&
                selected.bounds.minimum == selectedFromBatch.bounds.minimum &&
                selected.bounds.maximum == selectedFromBatch.bounds.maximum,
            "single and batch generation must return equivalent chunk results");
    const auto& left = nineChunks[1];
    const auto& right = nineChunks[2];
    require(left.placement.x + left.geometry.vertices[100].position.x ==
                right.placement.x + right.geometry.vertices[0].position.x,
            "adjacent chunks must share world-space border positions");
    require(std::vector<std::uint32_t>(left.geometry.indices.begin(),
                                       left.geometry.indices.begin() + 6) ==
                std::vector<std::uint32_t>{0, 101, 102, 0, 102, 1},
            "chunk cells must preserve the Heightfield diagonal and upward winding");

    bool rejectedZeroSize = false;
    bool rejectedMissingChunk = false;
    try { (void)motor::makeHeightfieldChunk(larger, 0, 0, 0); }
    catch (const std::invalid_argument&) { rejectedZeroSize = true; }
    try { (void)motor::makeHeightfieldChunk(larger, 3, 0); }
    catch (const std::out_of_range&) { rejectedMissingChunk = true; }
    require(rejectedZeroSize && rejectedMissingChunk,
            "chunk generation must reject invalid sizes and out-of-grid chunk requests");

    const motor::Heightfield slope{3, 3, {-2.0f, -1.0f, 0.0f,
                                          1.0f, 2.0f, 3.0f,
                                          4.0f, 5.0f, 6.0f},
                                   0.5f};
    const auto slopeChunks = motor::makeHeightfieldChunks(slope, 1);
    require(slopeChunks.size() == 4 &&
                slopeChunks[0].bounds.minimum == motor::Vec3{0.0f, -2.0f, 0.0f} &&
                slopeChunks[0].bounds.maximum == motor::Vec3{0.5f, 2.0f, 0.5f} &&
                slopeChunks[3].bounds.minimum.y == 2.0f &&
                slopeChunks[3].bounds.maximum.y == 6.0f,
            "sloped partial chunks must report tight local bounds from their shared samples");

    const motor::Heightfield fractional{9, 3, std::vector<float>(27, 0.0f), 0.1f};
    const motor::Heightfield fractionalEdge{4, 2, std::vector<float>(8, 0.0f), 0.1f};
    const motor::Vec3 fractionalPlacement{100.0f, 0.0f, 20.0f};
    const float fractionalEndpoint = fractionalPlacement.x + 3.0f * 0.1f;
    require(motor::heightfieldGroundHeight(fractionalEdge, fractionalEndpoint,
                                           fractionalPlacement.z + 0.05f,
                                           fractionalPlacement).has_value(),
            "the exact float world endpoint of a placed fractional Heightfield must remain queryable");
    require(!motor::heightfieldGroundHeight(
                fractionalEdge, std::nextafter(fractionalEndpoint,
                                               std::numeric_limits<float>::infinity()),
                fractionalPlacement.z + 0.05f, fractionalPlacement),
            "a point just beyond the placed fractional Heightfield endpoint must remain outside");
    const motor::Heightfield largePlacementEdge{2, 2,
        {0.0f, 1.0f, 0.0f, 1.0f}, 0.1f};
    const motor::Vec3 largePlacement{500000.0f, 0.0f, 500000.0f};
    const auto largeStartHeight = motor::heightfieldGroundHeight(
        largePlacementEdge, largePlacement.x, largePlacement.z + 0.05f,
        largePlacement);
    const float largeEndpoint = largePlacement.x + 1.0f * largePlacementEdge.spacing;
    const auto largeEndpointHeight = motor::heightfieldGroundHeight(
        largePlacementEdge, largeEndpoint, largePlacement.z + 0.05f,
        largePlacement);
    require(largeStartHeight && *largeStartHeight == 0.0f &&
                largeEndpointHeight && std::abs(*largeEndpointHeight - 1.0f) < 1.0e-6f,
            "both large placed fractional endpoints must interpolate the rendered edges exactly");
    require(!motor::heightfieldGroundHeight(
                largePlacementEdge,
                std::nextafter(largeEndpoint, std::numeric_limits<float>::infinity()),
                largePlacement.z + 0.05f, largePlacement),
            "large placed fractional endpoint must reject the next representable outside point");
    const motor::Heightfield largeSeam{3, 2,
        {0.0f, 1.0f, 3.0f, 0.0f, 1.0f, 3.0f}, 0.1f};
    const auto largeSeamChunks = motor::makeHeightfieldChunks(largeSeam, 1);
    const float seamX = largePlacement.x + 1.0f * largeSeam.spacing;
    const float seamZ = largePlacement.z + 0.05f;
    const auto seamFace = motor::heightfieldGroundFace(
        largeSeam, seamX, seamZ, largePlacement);
    const auto& rightChunk = largeSeamChunks[1];
    const auto rightFace = motor::heightfieldGroundFace(
        motor::Heightfield{2, 2, {1.0f, 3.0f, 1.0f, 3.0f}, 0.1f},
        seamX, seamZ,
        {largePlacement.x + rightChunk.placement.x, 0.0f, largePlacement.z});
    require(seamFace && rightFace && seamFace->height == rightFace->height &&
                seamFace->normal == rightFace->normal && seamFace->height == 1.0f,
            "large placed fractional seam must agree with the adjacent rendered chunk face");
    require(seamFace->normal.x < -0.99f && seamFace->normal.y > 0.04f &&
                seamFace->normal.y < 0.05f,
            "large placed seam normal must use the rounded rendered cell width");

    const motor::Heightfield placedChunksField{3, 2,
        {0.0f, 1.0f, 1.0f, 0.0f, 1.0f, 1.0f}, 0.1f};
    const motor::Vec3 placedChunksOrigin{1000000.0f, 0.0f, 0.0f};
    const auto placedChunks = motor::makeHeightfieldChunks(
        placedChunksField, placedChunksOrigin, 1);
    const auto& placedRightChunk = placedChunks[1];
    const float renderedEndpoint =
        placedChunksOrigin.x + placedRightChunk.placement.x +
        placedRightChunk.geometry.vertices[1].position.x;
    const float queriedEndpoint = placedChunksOrigin.x + 2.0f * placedChunksField.spacing;
    const auto placedEndpointFace = motor::heightfieldGroundFace(
        placedChunksField, queriedEndpoint, 0.05f, placedChunksOrigin);
    const auto placedMiddleFace = motor::heightfieldGroundFace(
        placedChunksField, placedChunksOrigin.x + 0.15625f, 0.05f,
        placedChunksOrigin);
    require(placedChunks.size() == 2 && renderedEndpoint == queriedEndpoint &&
                placedEndpointFace && placedEndpointFace->height == 1.0f &&
                placedMiddleFace && placedMiddleFace->normal == motor::Vec3{0.0f, 1.0f, 0.0f},
            "placed chunk vertices, endpoint queries and far-cell normals must share rounded world samples");

    const auto fractionalChunks = motor::makeHeightfieldChunks(fractional, 1);
    const auto fractionalWhole = motor::makeHeightfieldGeometry(fractional);
    for (std::size_t chunkIndex = 0; chunkIndex < fractionalChunks.size(); ++chunkIndex)
    {
        const auto& chunk = fractionalChunks[chunkIndex];
        const auto chunkColumn = chunkIndex % 8;
        const auto chunkRow = chunkIndex / 8;
        const auto globalColumn = chunkColumn;
        const auto globalRow = chunkRow;
        const auto wholePosition = fractionalWhole.vertices[
            globalRow * fractional.columns + globalColumn].position;
        const auto reconstructedX = chunk.placement.x + chunk.geometry.vertices[0].position.x;
        const auto reconstructedZ = chunk.placement.z + chunk.geometry.vertices[0].position.z;
        require(reconstructedX == wholePosition.x && reconstructedZ == wholePosition.z,
                "fractional chunk borders must reconstruct the same global sample position");
        require(chunk.bounds.maximum.x == chunk.geometry.vertices[1].position.x &&
                    chunk.bounds.maximum.z == chunk.geometry.vertices[2].position.z,
                "fractional chunk bounds must include their actual final sample offsets");
        if (chunkColumn + 1 < 8)
        {
            const auto& right = fractionalChunks[chunkIndex + 1];
            const auto leftEdge = chunk.geometry.vertices[1].position.x + chunk.placement.x;
            require(leftEdge == right.placement.x,
                    "fractional adjacent chunk edges must meet without a crack");
        }
        if (chunkRow + 1 < 2)
        {
            const auto& below = fractionalChunks[chunkIndex + 8];
            const auto bottomEdge = chunk.geometry.vertices[2].position.z + chunk.placement.z;
            require(bottomEdge == below.placement.z,
                    "fractional adjacent chunk rows must meet without a crack");
        }
    }
}

void testHeightfieldGravity()
{
    const motor::Heightfield ground{2, 2, {0.0f, 0.0f, 0.0f, 0.0f}, 1.0f};
    motor::ECS<> world;
    const auto falling = world.addEntity();
    world.addComponent<motor::CTransform3D>(falling).position = {0.5f, 10.0f, 0.5f};
    world.addComponent<motor::CCharacterGravity3D>(falling).footOffset = 1.0f;

    for (int frame = 0; frame < 120; ++frame)
        motor::updateHeightfieldGravity(world, ground, 1.0f / 60.0f);
    require(world.getComponent<motor::CTransform3D>(falling).position.y == 1.0f &&
                world.getComponent<motor::CCharacterGravity3D>(falling).verticalVelocity == 0.0f &&
                world.getComponent<motor::CCharacterGravity3D>(falling).grounded,
            "falling character must stop with its feet on the ground without residual speed");

    const auto buried = world.addEntity();
    world.addComponent<motor::CTransform3D>(buried).position = {0.5f, -4.0f, 0.5f};
    world.addComponent<motor::CCharacterGravity3D>(buried).footOffset = 0.75f;
    motor::updateHeightfieldGravity(world, ground, 0.0f);
    require(world.getComponent<motor::CTransform3D>(buried).position.y == 0.75f &&
                world.getComponent<motor::CCharacterGravity3D>(buried).verticalVelocity == 0.0f &&
                world.getComponent<motor::CCharacterGravity3D>(buried).grounded,
            "a character starting below ground must be resolved at its feet");

    const motor::Heightfield decimalGround{2, 2, {0.1f, 0.1f, 0.1f, 0.1f}, 1.0f};
    const auto decimalContact = world.addEntity();
    world.addComponent<motor::CTransform3D>(decimalContact).position = {0.5f, 1.8f, 0.5f};
    auto& decimalGravity = world.addComponent<motor::CCharacterGravity3D>(decimalContact);
    decimalGravity.footOffset = 1.7f;
    decimalGravity.grounded = true;
    motor::updateHeightfieldGravity(world, decimalGround, 0.0f);
    require(decimalGravity.grounded && decimalGravity.verticalVelocity == 0.0f,
            "zero-time gravity update must preserve decimal grounded contact after float rounding");

    for (int frame = 0; frame < 180; ++frame)
        motor::updateHeightfieldGravity(world, ground, frame % 2 == 0 ? 0.005f : 0.035f);
    require(world.getComponent<motor::CTransform3D>(falling).position.y == 1.0f &&
                world.getComponent<motor::CCharacterGravity3D>(falling).verticalVelocity == 0.0f &&
                world.getComponent<motor::CCharacterGravity3D>(falling).grounded,
            "repeated updates at rest and variable frame intervals must not accumulate downward speed");

    const auto variable = world.addEntity();
    world.addComponent<motor::CTransform3D>(variable).position = {0.5f, 3.0f, 0.5f};
    world.addComponent<motor::CCharacterGravity3D>(variable).footOffset = 0.5f;
    motor::updateHeightfieldGravity(world, ground, 0.1f);
    motor::updateHeightfieldGravity(world, ground, 0.2f);
    const auto& variableState = world.getComponent<motor::CCharacterGravity3D>(variable);
    require(!variableState.grounded &&
                std::abs(variableState.verticalVelocity + 2.943f) < 1e-5f &&
                std::abs(world.getComponent<motor::CTransform3D>(variable).position.y - 2.3133f) < 1e-5f,
            "variable frame intervals must integrate gravity from the prior vertical velocity");
}

void testHeightfieldCharacterMovement()
{
    const motor::Heightfield flat{8, 8, std::vector<float>(64, 2.0f), 1.0f};
    const auto makeCharacter = [](motor::ECS<>& world, motor::Vec3 position) {
        const auto entity = world.addEntity();
        world.addComponent<motor::CTransform3D>(entity).position = position;
        auto& gravity = world.addComponent<motor::CCharacterGravity3D>(entity);
        gravity.footOffset = 1.7f;
        gravity.grounded = true;
        return entity;
    };
    const auto addMovement = [](motor::ECS<>& world,
                                motor::EntityID entity) -> motor::CCharacterMovement3D& {
        return world.addComponent<motor::CCharacterMovement3D>(entity);
    };

    // Equivalent elapsed time must produce equivalent displacement regardless of frame partition.
    motor::ECS<> fineWorld;
    motor::ECS<> coarseWorld;
    const auto fine = makeCharacter(fineWorld, {3.5f, 3.7f, 3.5f});
    const auto coarse = makeCharacter(coarseWorld, {3.5f, 3.7f, 3.5f});
    addMovement(fineWorld, fine).input = {0.0f, 1.0f};
    addMovement(coarseWorld, coarse).input = {0.0f, 1.0f};
    for (int frame = 0; frame < 30; ++frame)
        motor::updateHeightfieldCharacterMovement(fineWorld, flat, 1.0f / 60.0f, 0.0f);
    motor::updateHeightfieldCharacterMovement(coarseWorld, flat, 0.5f, 0.0f);
    const auto finePosition = fineWorld.getComponent<motor::CTransform3D>(fine).position;
    const auto coarsePosition = coarseWorld.getComponent<motor::CTransform3D>(coarse).position;
    require(std::abs(finePosition.z - coarsePosition.z) < 1e-5f,
            "equal walking time must produce equal travel across frame intervals");

    // Walking and running speeds are configurable and switching is immediate.
    auto& pace = fineWorld.getComponent<motor::CCharacterMovement3D>(fine);
    pace.walkingSpeed = 2.0f;
    pace.runningSpeed = 5.0f;
    pace.running = true;
    const float beforeRun = finePosition.z;
    motor::updateHeightfieldCharacterMovement(fineWorld, flat, 0.2f, 0.0f);
    require(std::abs(fineWorld.getComponent<motor::CTransform3D>(fine).position.z -
                     (beforeRun - 1.0f)) < 1e-5f,
            "running must use the configured running speed");
    pace.running = false;
    const float beforeWalk = fineWorld.getComponent<motor::CTransform3D>(fine).position.z;
    motor::updateHeightfieldCharacterMovement(fineWorld, flat, 0.25f, 0.0f);
    require(std::abs(fineWorld.getComponent<motor::CTransform3D>(fine).position.z -
                     (beforeWalk - 0.5f)) < 1e-5f,
            "walking must use the configured walking speed after a run");

    // A descending rendered surface remains in contact, including through a chunk seam.
    std::vector<float> descending;
    for (int row = 0; row < 3; ++row)
        for (int column = 0; column < 5; ++column)
            descending.push_back(4.0f - static_cast<float>(column));
    const motor::Heightfield slope{5, 3, descending, 1.0f};
    const auto chunks = motor::makeHeightfieldChunks(slope, 2);
    require(chunks.size() == 2 && chunks[0].placement.x + 2.0f == chunks[1].placement.x,
            "walking fixture must cross a generated chunk seam");
    motor::ECS<> slopeWorld;
    const auto walker = makeCharacter(slopeWorld, {1.5f, 4.7f, 1.0f});
    auto& slopeMovement = addMovement(slopeWorld, walker);
    slopeMovement.input = {0.0f, 1.0f};
    slopeMovement.walkingSpeed = 2.0f;
    motor::updateHeightfieldCharacterMovement(slopeWorld, slope, 1.0f, 1.57079632679f);
    const auto slopePosition = slopeWorld.getComponent<motor::CTransform3D>(walker).position;
    require(std::abs(slopePosition.x - 3.5f) < 1e-5f &&
                std::abs(slopePosition.y - 2.2f) < 1e-5f &&
                slopeWorld.getComponent<motor::CCharacterGravity3D>(walker).grounded &&
                slopeWorld.getComponent<motor::CCharacterGravity3D>(walker).verticalVelocity == 0.0f,
            "grounded movement must descend while retaining foot contact across a chunk seam");

    // Diagonal input is normalized; at an outer corner it stops at the field boundary.
    motor::ECS<> diagonalWorld;
    const auto diagonal = makeCharacter(diagonalWorld, {6.5f, 3.7f, 0.5f});
    auto& diagonalMovement = addMovement(diagonalWorld, diagonal);
    diagonalMovement.input = {1.0f, -1.0f};
    diagonalMovement.walkingSpeed = 1.0f;
    motor::updateHeightfieldCharacterMovement(diagonalWorld, flat, 0.5f, 0.0f);
    const auto diagonalPosition = diagonalWorld.getComponent<motor::CTransform3D>(diagonal).position;
    require(std::abs(std::hypot(diagonalPosition.x - 6.5f,
                                diagonalPosition.z - 0.5f) - 0.5f) < 1e-5f,
            "diagonal movement must be normalized to the walking speed");
    diagonalMovement.input = {1.0f, -1.0f};
    motor::updateHeightfieldCharacterMovement(diagonalWorld, flat, 10.0f, 0.0f);
    const auto corner = diagonalWorld.getComponent<motor::CTransform3D>(diagonal).position;
    require(corner.x == 7.0f && corner.z == 7.0f &&
                diagonalWorld.getComponent<motor::CCharacterGravity3D>(diagonal).grounded,
            "movement must stop at the outer Heightfield corner and retain contact");

    // Uphill motion uses the terrain grade in the requested direction. The
    // default 45 degree limit is inclusive; downhill and cross-slope travel
    // remain available on a face that is too steep to climb.
    constexpr float pi = 3.14159265358979323846f;
    const auto moveOnSlope = [&](float angle, motor::Vec2 input, float yaw,
                                 motor::Vec3 start, float seconds = 0.4f,
                                 float limit = 0.7853981633974483f) {
        const float risePerSample = std::tan(angle);
        std::vector<float> elevations;
        for (int row = 0; row < 4; ++row)
            for (int column = 0; column < 4; ++column)
                elevations.push_back(risePerSample * static_cast<float>(column));
        const motor::Heightfield field{4, 4, elevations, 1.0f};
        motor::ECS<> world;
        const auto entity = makeCharacter(world, start);
        auto& movement = addMovement(world, entity);
        movement.input = input;
        movement.walkingSpeed = 1.0f;
        movement.maxUphillAngleRadians = limit;
        motor::updateHeightfieldCharacterMovement(world, field, seconds, yaw);
        return world.getComponent<motor::CTransform3D>(entity).position;
    };
    constexpr float uphillYaw = pi / 2.0f;
    const auto belowLimit = moveOnSlope(44.0f * pi / 180.0f, {0.0f, 1.0f}, uphillYaw,
                                        {0.5f, 2.0f, 1.0f});
    const auto atLimit = moveOnSlope(pi / 4.0f, {0.0f, 1.0f}, uphillYaw,
                                     {0.5f, 2.0f, 1.0f});
    const auto aboveLimit = moveOnSlope(46.0f * pi / 180.0f, {0.0f, 1.0f}, uphillYaw,
                                        {0.5f, 2.0f, 1.0f});
    require(belowLimit.x > 0.5f && atLimit.x > 0.5f && aboveLimit.x == 0.5f,
            "uphill movement must accept below and at the configured limit and block above it");
    const auto customBelow = moveOnSlope(25.0f * pi / 180.0f, {0.0f, 1.0f}, uphillYaw,
                                         {0.5f, 2.0f, 1.0f}, 0.4f, 30.0f * pi / 180.0f);
    const auto customAbove = moveOnSlope(35.0f * pi / 180.0f, {0.0f, 1.0f}, uphillYaw,
                                         {0.5f, 2.0f, 1.0f}, 0.4f, 30.0f * pi / 180.0f);
    require(customBelow.x > 0.5f && customAbove.x == 0.5f,
            "the configured uphill angle must control the climb threshold");
    const auto downhill = moveOnSlope(60.0f * pi / 180.0f, {0.0f, 1.0f}, -uphillYaw,
                                      {1.0f, 2.0f, 1.0f});
    const auto crossSlope = moveOnSlope(60.0f * pi / 180.0f, {0.0f, 1.0f}, 0.0f,
                                        {1.0f, 2.0f, 1.0f});
    require(downhill.x < 1.0f && crossSlope.z < 1.0f,
            "a steep face must still allow downhill and cross-slope travel");

    // Preserve the double interval sample at large placed coordinates. A
    // float midpoint can round onto the far (flat) sample seam and hide the
    // steep face crossed by this short step.
    const auto movePlacedStep = [&](float spacing, float origin, float startOffset,
                                    float distance, std::vector<float> elevations,
                                    float yaw = 1.57079632679f) {
        const motor::Heightfield field{elevations.size() / 2, 2,
                                       std::move(elevations), spacing};
        motor::ECS<> world;
        const auto entity = makeCharacter(world, {origin + startOffset, 0.0f, 0.0f});
        auto& movement = addMovement(world, entity);
        movement.input = {0.0f, 1.0f};
        movement.walkingSpeed = distance;
        const motor::Vec3 placement{origin, 0.0f, 0.0f};
        motor::updateHeightfieldCharacterMovement(world, field, 1.0f, yaw, placement);
        return world.getComponent<motor::CTransform3D>(entity).position;
    };
    const auto roundedMidpointAscent = movePlacedStep(
        0.1f, 500000.0f, 0.15625f, 0.03125f,
        {0.0f, 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f});
    require(roundedMidpointAscent.x == 500000.15625f,
            "placed short uphill step must be blocked when its float midpoint rounds onto the far seam");
    const auto halfSpacingAscent = movePlacedStep(
        0.125f, 1000000.0f, 0.0625f, 0.0625f,
        {0.0f, 1.0f, 1.0f, 0.0f, 1.0f, 1.0f});
    require(halfSpacingAscent.x == 1000000.0625f,
            "placed half-spacing uphill step must not round its midpoint onto the flat seam");

    // A diagonal climb crosses the rendered mesh's cell and triangle
    // boundaries. Its directional grade has the same 45 degree limit.
    const auto moveOnDiagonalSlope = [&](float angle) {
        const float perXrise = std::tan(angle) * 2.0f / std::sqrt(5.0f);
        const float perZrise = std::tan(angle) / std::sqrt(5.0f);
        std::vector<float> elevations;
        for (int row = 0; row < 4; ++row)
            for (int column = 0; column < 4; ++column)
                elevations.push_back(perXrise * static_cast<float>(column) +
                                     perZrise * static_cast<float>(row));
        const motor::Heightfield field{4, 4, elevations, 1.0f};
        motor::ECS<> world;
        const auto entity = makeCharacter(world, {0.25f, 2.0f, 0.25f});
        auto& movement = addMovement(world, entity);
        movement.input = {3.0f, 1.0f};
        movement.walkingSpeed = 1.0f;
        motor::updateHeightfieldCharacterMovement(world, field, 2.3f, pi / 4.0f);
        return world.getComponent<motor::CTransform3D>(entity).position;
    };
    const auto diagonalAtLimit = moveOnDiagonalSlope(pi / 4.0f);
    const auto diagonalAboveLimit = moveOnDiagonalSlope(50.0f * pi / 180.0f);
    require(diagonalAtLimit.x > 0.25f && diagonalAtLimit.z > 0.25f &&
                diagonalAboveLimit.x == 0.25f && diagonalAboveLimit.z == 0.25f,
            "diagonal uphill movement across terrain triangles must respect the slope limit");

    motor::ECS<> invalidLimitWorld;
    const auto invalidLimitWalker = makeCharacter(invalidLimitWorld, {0.5f, 2.0f, 0.5f});
    addMovement(invalidLimitWorld, invalidLimitWalker).maxUphillAngleRadians = -0.1f;
    bool rejectedInvalidLimit = false;
    try
    {
        motor::updateHeightfieldCharacterMovement(invalidLimitWorld, flat, 0.1f, 0.0f);
    }
    catch (const std::invalid_argument&)
    {
        rejectedInvalidLimit = true;
    }
    require(rejectedInvalidLimit,
            "uphill angle must reject values outside the supported [0, pi/2] range");
}
void testPrimitiveGeometry()
{
    const auto requireTrianglesAreValid = [](const motor::Geometry3D& geometry,
                                            const char* indexMessage,
                                            const char* areaMessage) {
        for (std::size_t triangle = 0; triangle < geometry.indices.size(); triangle += 3)
        {
            const auto i0 = geometry.indices[triangle];
            const auto i1 = geometry.indices[triangle + 1];
            const auto i2 = geometry.indices[triangle + 2];
            require(i0 < geometry.vertices.size() && i1 < geometry.vertices.size() &&
                        i2 < geometry.vertices.size(),
                    indexMessage);
            const auto& a = geometry.vertices[i0].position;
            const auto& b = geometry.vertices[i1].position;
            const auto& c = geometry.vertices[i2].position;
            require((b - a).cross(c - a).length() > 0.0f, areaMessage);
        }
    };
    const auto sameColor = [](motor::Color lhs, motor::Color rhs) {
        return lhs.r == rhs.r && lhs.g == rhs.g && lhs.b == rhs.b && lhs.a == rhs.a;
    };
    const motor::Geometry3D box = motor::makeBoxGeometry();
    require(box.vertices.size() == 24 && box.indices.size() == 36,
            "unit box must contain four vertices and two triangles per face");
    for (const auto& vertex : box.vertices)
    {
        require(vertex.position.x >= -0.5f && vertex.position.x <= 0.5f &&
                    vertex.position.y >= -0.5f && vertex.position.y <= 0.5f &&
                    vertex.position.z >= -0.5f && vertex.position.z <= 0.5f,
                "unit box vertices must be centered at the origin");
    }
    bool reachesBoxExtents[6]{};
    for (const auto& vertex : box.vertices)
    {
        reachesBoxExtents[0] = reachesBoxExtents[0] || vertex.position.x == -0.5f;
        reachesBoxExtents[1] = reachesBoxExtents[1] || vertex.position.x == 0.5f;
        reachesBoxExtents[2] = reachesBoxExtents[2] || vertex.position.y == -0.5f;
        reachesBoxExtents[3] = reachesBoxExtents[3] || vertex.position.y == 0.5f;
        reachesBoxExtents[4] = reachesBoxExtents[4] || vertex.position.z == -0.5f;
        reachesBoxExtents[5] = reachesBoxExtents[5] || vertex.position.z == 0.5f;
    }
    for (const bool reached : reachesBoxExtents)
    {
        require(reached, "unit box must span one meter on every axis");
    }
    requireTrianglesAreValid(box, "box triangle index must address a vertex",
                             "box triangles must have nonzero area");
    for (std::size_t face = 0; face < 6; ++face)
    {
        const auto color = box.vertices[face * 4].color;
        for (std::size_t vertex = 1; vertex < 4; ++vertex)
        {
            require(sameColor(box.vertices[face * 4 + vertex].color, color),
                    "box face must have a consistent vertex color");
        }
    }
    for (std::size_t first = 0; first < 6; ++first)
    {
        for (std::size_t second = first + 1; second < 6; ++second)
        {
            require(!sameColor(box.vertices[first * 4].color,
                               box.vertices[second * 4].color),
                    "box faces must use distinguishable colors");
        }
    }

    const motor::Geometry3D plane = motor::makePlaneGeometry();
    require(plane.vertices.size() == 4 && plane.indices.size() == 6,
            "unit plane must contain two triangles");
    bool reachesPlaneExtents[4]{};
    for (const auto& vertex : plane.vertices)
    {
        require(vertex.position.x >= -0.5f && vertex.position.x <= 0.5f &&
                    vertex.position.z >= -0.5f && vertex.position.z <= 0.5f &&
                    vertex.position.y == 0.0f,
                "unit plane must span one meter on XZ at Y zero");
        reachesPlaneExtents[0] = reachesPlaneExtents[0] || vertex.position.x == -0.5f;
        reachesPlaneExtents[1] = reachesPlaneExtents[1] || vertex.position.x == 0.5f;
        reachesPlaneExtents[2] = reachesPlaneExtents[2] || vertex.position.z == -0.5f;
        reachesPlaneExtents[3] = reachesPlaneExtents[3] || vertex.position.z == 0.5f;
    }
    for (const bool reached : reachesPlaneExtents)
    {
        require(reached, "unit plane must reach both endpoints on X and Z");
    }
    requireTrianglesAreValid(plane, "plane triangle index must address a vertex",
                             "plane triangles must have nonzero area");
}

void testRandomArray()
{
    const auto first = motor::generateRandomArray(16, 12345, -5, 5);
    const auto second = motor::generateRandomArray(16, 12345, -5, 5);
    require(first == second, "seeded random arrays differ");
}

void testSharedMeshHandle()
{
    motor::ECS<> world;
    const auto first = world.addEntity();
    const auto second = world.addEntity();
    const motor::MeshHandle shared{42};

    world.addComponent<motor::CMesh>(first, shared);
    world.copyComponent<motor::CMesh>(second, first);
    require(world.getComponent<motor::CMesh>(first).mesh == shared &&
                world.getComponent<motor::CMesh>(second).mesh == shared,
            "copied mesh components must refer to the same renderer mesh");

    world.removeEntity(first);
    require(!world.hasComponent<motor::CMesh>(first) &&
                world.getComponent<motor::CMesh>(second).mesh == shared,
            "removing one entity must preserve the other mesh reference");
}

struct Recording3DDrawTarget
{
    struct Submission
    {
        motor::MeshHandle mesh;
        motor::Mat4 model;
    };
    std::vector<Submission> submissions;

    void draw(motor::MeshHandle mesh, const motor::Mat4& model)
    {
        submissions.push_back({mesh, model});
    }
};

void testWorld3DSubmission()
{
    motor::ECS<> world;
    const auto first = world.addEntity();
    const auto shared = world.addEntity();
    const auto transformOnly = world.addEntity();
    const auto meshOnly = world.addEntity();
    const auto spriteOnly = world.addEntity();

    const motor::MeshHandle mesh{73};
    motor::CTransform3D firstTransform;
    firstTransform.position = {2.0f, 3.0f, -4.0f};
    firstTransform.scale = {2.0f, 1.0f, 3.0f};
    world.addComponent<motor::CTransform3D>(first, firstTransform);
    world.addComponent<motor::CMesh>(first, mesh);
    world.addComponent<motor::CTransform3D>(shared, motor::CTransform3D{});
    world.copyComponent<motor::CMesh>(shared, first);
    world.addComponent<motor::CTransform3D>(transformOnly, motor::CTransform3D{});
    world.addComponent<motor::CMesh>(meshOnly, mesh);
    world.addComponent<motor::CSprite>(spriteOnly);

    Recording3DDrawTarget target;
    motor::submitWorld3D(world, target);
    require(target.submissions.size() == 2,
            "3D submission must skip entities missing either 3D component and 2D entities");
    const auto firstSubmission = std::find_if(
        target.submissions.begin(), target.submissions.end(),
        [](const auto& submission) {
            const auto origin = submission.model.transformPoint({0, 0, 0});
            return origin.x == 2.0f && origin.y == 3.0f && origin.z == -4.0f;
        });
    require(firstSubmission != target.submissions.end() &&
                firstSubmission->mesh == mesh,
            "3D submission must preserve mesh identity and model translation");
    require(firstSubmission->model.transformPoint({1, 0, 0}).x == 4.0f,
            "3D submission must preserve entity scale in model transform");

    target.submissions.clear();
    world.removeEntity(first);
    motor::submitWorld3D(world, target);
    require(target.submissions.size() == 1 && target.submissions[0].mesh == mesh &&
                target.submissions[0].model.transformPoint({0, 0, 0}).x == 0.0f,
            "removing one shared mesh instance must update later submissions");
}

void testWorld3DVisibilitySubmission()
{
    motor::ECS<> world;
    motor::Camera3D camera;
    const motor::ViewFrustum3D frustum(camera, 100, 100);

    const auto visible = world.addEntity();
    motor::CTransform3D visibleTransform;
    visibleTransform.position = {0.0f, 0.0f, -5.0f};
    world.addComponent<motor::CTransform3D>(visible, visibleTransform);
    world.addComponent<motor::CMesh>(visible, motor::MeshHandle{101});
    world.addComponent<motor::CBounds3D>(visible,
        motor::CBounds3D{{-0.5f, -0.5f, -0.5f}, {0.5f, 0.5f, 0.5f}});

    const auto outside = world.addEntity();
    motor::CTransform3D outsideTransform;
    outsideTransform.position = {100.0f, 0.0f, -5.0f};
    world.addComponent<motor::CTransform3D>(outside, outsideTransform);
    world.addComponent<motor::CMesh>(outside, motor::MeshHandle{102});
    world.addComponent<motor::CBounds3D>(outside,
        motor::CBounds3D{{-0.5f, -0.5f, -0.5f}, {0.5f, 0.5f, 0.5f}});

    const auto crossing = world.addEntity();
    motor::CTransform3D crossingTransform;
    crossingTransform.position = {3.0f, 0.0f, -5.0f};
    crossingTransform.scale = {2.0f, 1.0f, 1.0f};
    crossingTransform.rotation = motor::Quaternion::fromAxisAngleDegrees(
        {0.0f, 1.0f, 0.0f}, 30.0f);
    world.addComponent<motor::CTransform3D>(crossing, crossingTransform);
    world.addComponent<motor::CMesh>(crossing, motor::MeshHandle{103});
    world.addComponent<motor::CBounds3D>(crossing,
        motor::CBounds3D{{-0.5f, -0.5f, -0.5f}, {0.5f, 0.5f, 0.5f}});

    const auto unbounded = world.addEntity();
    motor::CTransform3D unboundedTransform;
    unboundedTransform.position = {100.0f, 0.0f, -5.0f};
    world.addComponent<motor::CTransform3D>(unbounded, unboundedTransform);
    world.addComponent<motor::CMesh>(unbounded, motor::MeshHandle{104});

    Recording3DDrawTarget target;
    motor::submitWorld3D(world, target);
    require(target.submissions.size() == 4,
            "default world submission must remain unfiltered");

    target.submissions.clear();
    motor::submitWorld3D(world, target, frustum);
    require(target.submissions.size() == 3,
            "filtered submission must skip excluded bounds and keep unbounded entities");
    const auto hasMesh = [&target](std::uint32_t handle) {
        return std::any_of(target.submissions.begin(), target.submissions.end(),
            [handle](const auto& submission) {
                return submission.mesh == motor::MeshHandle{handle};
            });
    };
    require(hasMesh(101) && hasMesh(103) && hasMesh(104) && !hasMesh(102),
            "filtered submission must retain inside, transformed crossing and unbounded meshes");
    const auto moved = std::find_if(target.submissions.begin(), target.submissions.end(),
        [](const auto& submission) {
            return submission.mesh == motor::MeshHandle{103};
        });
    require(moved != target.submissions.end() &&
                moved->model.transformPoint({0, 0, 0}).x == 3.0f,
            "filtered submission must preserve the current transformed model matrix");

    outsideTransform.position = {0.0f, 0.0f, -5.0f};
    world.getComponent<motor::CTransform3D>(outside) = outsideTransform;
    target.submissions.clear();
    motor::submitWorld3D(world, target, frustum);
    require(target.submissions.size() == 4 && hasMesh(102),
            "filtered submission must use an entity's current transform");
}

void testSpectatorControls()
{
    example3d::SpectatorControls controls;
    controls.handle({motor::InputEvent::Type::Press, motor::InputCode::MouseLeft});
    require(controls.captured(), "left click must capture spectator look");
    controls.handle({motor::InputEvent::Type::Press, motor::InputCode::W});
    controls.handle({motor::InputEvent::Type::Press, motor::InputCode::Space});
    const auto start = controls.position();
    controls.update(1.0f);
    require(std::abs(controls.position().x) < 0.001f &&
                std::abs((controls.position().y - start.y) - 3.53553f) < 0.001f &&
                std::abs((controls.position().z - start.z) + 3.53553f) < 0.001f,
            "combined forward and rise movement must normalize and use seconds");
    controls.handle({motor::InputEvent::Type::RelativePointerMove, {}, 1000, -1000});
    require(controls.pitchDegrees() <= 89.0f && controls.pitchDegrees() > 88.0f,
            "mouse pitch must clamp short of vertical");
    controls.handle({motor::InputEvent::Type::Release, motor::InputCode::W});
    const auto altitudeStart = controls.position();
    controls.update(1.0f);
    require(std::abs((controls.position().y - altitudeStart.y) - 5.0f) < 0.001f &&
                std::abs(controls.position().z - altitudeStart.z) < 0.001f,
            "Space must rise along world Y regardless of camera pitch");
    controls.handle({motor::InputEvent::Type::FocusLost});
    require(!controls.captured(), "focus loss must release spectator look");
    const auto position = controls.position();
    controls.update(1.0f);
    require(controls.position() == position,
            "focus loss must clear held movement keys");
    controls.handle({motor::InputEvent::Type::Press, motor::InputCode::MouseLeft});
    controls.handle({motor::InputEvent::Type::Press, motor::InputCode::W});
    controls.handle({motor::InputEvent::Type::Press, motor::InputCode::Escape});
    require(!controls.captured(), "Escape must release spectator look");
    const auto released = controls.position();
    controls.update(1.0f);
    require(controls.position() == released,
            "Escape must clear held movement keys");

    example3d::SpectatorControls pitched;
    pitched.handle({motor::InputEvent::Type::Press, motor::InputCode::MouseLeft});
    pitched.handle({motor::InputEvent::Type::RelativePointerMove, {}, 0, -375});
    const auto pitchedStart = pitched.position();
    pitched.handle({motor::InputEvent::Type::Press, motor::InputCode::W});
    pitched.update(1.0f);
    require(pitched.position().y > 5.0f &&
                pitched.position().z < -2.0f,
            "pitched W must pass through the obstacle position without collision");
    pitched.handle({motor::InputEvent::Type::Release, motor::InputCode::W});
    const auto afterForward = pitched.position();
    pitched.update(1.0f);
    require(pitched.position() == afterForward,
            "released W must leave the spectator stationary");
    pitched.handle({motor::InputEvent::Type::Press, motor::InputCode::S});
    pitched.update(1.0f);
    require(pitched.position().y < afterForward.y &&
                pitched.position().z > afterForward.z,
            "S must fly backward along pitched camera direction");

    example3d::SpectatorControls strafe;
    const auto strafeStart = strafe.position();
    strafe.handle({motor::InputEvent::Type::Press, motor::InputCode::D});
    strafe.update(1.0f);
    require(std::abs((strafe.position().x - strafeStart.x) - 5.0f) < 0.001f,
            "D must strafe right");
    strafe.handle({motor::InputEvent::Type::Release, motor::InputCode::D});
    strafe.handle({motor::InputEvent::Type::Press, motor::InputCode::A});
    strafe.update(1.0f);
    require(std::abs(strafe.position().x - strafeStart.x) < 0.001f,
            "A must strafe left");
    strafe.handle({motor::InputEvent::Type::Release, motor::InputCode::A});
    strafe.handle({motor::InputEvent::Type::Press, motor::InputCode::LeftShift});
    const float altitude = strafe.position().y;
    strafe.update(1.0f);
    require(std::abs((strafe.position().y - altitude) + 5.0f) < 0.001f,
            "Shift must descend along world Y");
    strafe.handle({motor::InputEvent::Type::Release, motor::InputCode::LeftShift});
    const auto afterShift = strafe.position();
    strafe.update(1.0f);
    require(strafe.position() == afterShift,
            "released Shift must leave the spectator stationary");
}
} // namespace

int main()
{
    try
    {
        testCameraView();
        testShake();
        testPan();
        testSubpixelPan();
        testVec2();
        testVec3();
        testQuaternionRotation();
        testMat4();
        testTransform3D();
        testCamera3DProjection();
        testDirectionalShadowCoverage();
        testViewFrustum3D();
        testPrimitiveGeometry();
        testHeightfieldGeometry();
        testHeightfieldGroundQuery();
        testHeightfieldGroundFaceQuery();
        testHeightfieldChunks();
        testHeightfieldGravity();
        testHeightfieldCharacterMovement();
        testRandomArray();
        testSharedMeshHandle();
        testWorld3DSubmission();
        testWorld3DVisibilitySubmission();
        testSpectatorControls();
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return 0;
}
