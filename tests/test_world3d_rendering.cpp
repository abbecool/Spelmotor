#include <motor/Engine.hpp>
#include <motor/ECS.hpp>
#include <motor/Components3D.hpp>
#include <motor/render3d/WorldSubmission3D.hpp>
#include "test_require.hpp"

#include <glad/glad.h>
#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

namespace
{
struct Image
{
    int width;
    int height;
    std::vector<unsigned char> pixels;
};

Image renderWorld(motor::Engine& engine, const motor::ECS<>& world,
                  motor::MeshHandle box)
{
    auto& renderer = engine.renderer3D();
    engine.beginFrame({17, 29, 43, 255});
    renderer.beginPass();
    motor::CTransform3D directTransform;
    directTransform.position = {0.0f, 0.5f, -5.0f};
    renderer.draw(box, directTransform);
    motor::submitWorld3D(world, renderer);
    renderer.endPass();

    int width = 0;
    int height = 0;
    SDL_GetWindowSizeInPixels(SDL_GL_GetCurrentWindow(), &width, &height);
    Image image{width, height,
                std::vector<unsigned char>(static_cast<std::size_t>(width) *
                                           static_cast<std::size_t>(height) * 4)};
    glReadBuffer(GL_BACK);
    glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE,
                 image.pixels.data());
    engine.endFrame();
    return image;
}

std::size_t countColor(const Image& image, unsigned char r, unsigned char g,
                       unsigned char b)
{
    std::size_t result = 0;
    for (std::size_t i = 0; i + 3 < image.pixels.size(); i += 4)
        if (std::abs(static_cast<int>(image.pixels[i]) - r) <= 2 &&
            std::abs(static_cast<int>(image.pixels[i + 1]) - g) <= 2 &&
            std::abs(static_cast<int>(image.pixels[i + 2]) - b) <= 2)
            ++result;
    return result;
}

int colorCenterX(const Image& image, unsigned char r, unsigned char g,
                 unsigned char b, int left, int right)
{
    int minX = right;
    int maxX = -1;
    for (int y = 0; y < image.height; ++y)
        for (int x = left; x < right; ++x)
        {
            const auto i = static_cast<std::size_t>((y * image.width + x) * 4);
            if (std::abs(static_cast<int>(image.pixels[i]) - r) <= 2 &&
                std::abs(static_cast<int>(image.pixels[i + 1]) - g) <= 2 &&
                std::abs(static_cast<int>(image.pixels[i + 2]) - b) <= 2)
            {
                minX = std::min(minX, x);
                maxX = std::max(maxX, x);
            }
        }
    return maxX < minX ? -1 : (minX + maxX) / 2;
}
} // namespace

int main()
{
    motor::EngineConfig config;
    config.title = "motor ECS 3D rendering test";
    config.width = 240;
    config.height = 160;
    config.driver = motor::RenderDriver::OpenGL;
    config.framerate = 0;
    motor::Engine engine(config);
    auto& renderer = engine.renderer3D();
    const auto box = renderer.createBox();
    const auto plane = renderer.createPlane();

    motor::ECS<> world;
    const auto ground = world.addEntity();
    motor::CTransform3D groundTransform;
    groundTransform.position = {0.0f, -0.5f, -5.0f};
    groundTransform.scale = {8.0f, 1.0f, 8.0f};
    world.addComponent<motor::CTransform3D>(ground, groundTransform);
    world.addComponent<motor::CMesh>(ground, plane);

    const auto leftBox = world.addEntity();
    motor::CTransform3D leftTransform;
    leftTransform.position = {-1.3f, 0.5f, -4.0f};
    world.addComponent<motor::CTransform3D>(leftBox, leftTransform);
    world.addComponent<motor::CMesh>(leftBox, box);

    const auto rightBox = world.addEntity();
    motor::CTransform3D rightTransform;
    rightTransform.position = {1.3f, 0.5f, -4.0f};
    world.addComponent<motor::CTransform3D>(rightBox, rightTransform);
    world.addComponent<motor::CMesh>(rightBox, box);

    const auto initial = renderWorld(engine, world, box);
    test::require(countColor(initial, 110, 150, 100) > 100,
                  "ECS plane did not render with its transformed size");
    test::require(countColor(initial, 70, 180, 90) > 100,
                  "ECS shared box instances did not render alongside a direct draw");
    const int leftCenter = colorCenterX(initial, 70, 180, 90, 0, initial.width / 2);
    const int rightCenter = colorCenterX(initial, 70, 180, 90,
                                         initial.width / 2, initial.width);
    test::require(leftCenter >= 0 && rightCenter >= 0 && leftCenter < rightCenter,
                  "two ECS entities did not render at their independent positions");

    world.getComponent<motor::CTransform3D>(rightBox).position.x = 2.4f;
    const auto moved = renderWorld(engine, world, box);
    const int unmovedLeftCenter = colorCenterX(moved, 70, 180, 90,
                                               0, moved.width / 2);
    const int movedRightCenter = colorCenterX(moved, 70, 180, 90,
                                              moved.width / 2, moved.width);
    test::require(movedRightCenter > rightCenter &&
                      std::abs(unmovedLeftCenter - leftCenter) <= 1,
                  "changing one ECS transform did not move only that instance");

    world.removeEntity(leftBox);
    const auto removed = renderWorld(engine, world, box);
    test::require(countColor(removed, 70, 180, 90) <
                      countColor(moved, 70, 180, 90) * 3 / 4,
                  "removed ECS entity remained in the rendered world");
}
