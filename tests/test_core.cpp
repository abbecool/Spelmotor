#include <motor/Camera2D.hpp>
#include <motor/RandomArray.hpp>
#include <motor/Vec2.hpp>

#include <cmath>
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
    camera.startShake(2, 32);
    camera.tick();
    const auto view = camera.view(1, {640, 360});
    require(view.cameraX == camera.position().x && view.cameraY == camera.position().y &&
                std::abs(view.cameraX - 30) <= 2 && std::abs(view.cameraY - 40) <= 2,
            "projection must use the shaken position within the requested bounds");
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

void testVec2()
{
    const motor::Vec2 direction{3.0f, 4.0f};
    const motor::Vec2 normalized = direction.norm();
    require(std::fabs(normalized.x - 0.6f) < 0.0001f &&
                std::fabs(normalized.y - 0.8f) < 0.0001f,
            "Vec2 normalization did not preserve direction");
}

void testRandomArray()
{
    const auto first = motor::generateRandomArray(16, 12345, -5, 5);
    const auto second = motor::generateRandomArray(16, 12345, -5, 5);
    require(first == second, "seeded random arrays differ");
}
} // namespace

int main()
{
    try
    {
        testCameraView();
        testShake();
        testPan();
        testVec2();
        testRandomArray();
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return 0;
}
