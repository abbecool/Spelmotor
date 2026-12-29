#include <motor/Camera2D.hpp>
#include <motor/Components3D.hpp>
#include <motor/ECS.hpp>
#include <motor/RandomArray.hpp>
#include <motor/Vec2.hpp>
#include <motor/math/Vec3.hpp>
#include <motor/math/Quaternion.hpp>
#include <motor/math/Mat4.hpp>

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <stdexcept>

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
        testRandomArray();
        testSharedMeshHandle();
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return 0;
}
