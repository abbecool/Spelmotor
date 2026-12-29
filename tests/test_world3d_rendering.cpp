#include <motor/Engine.hpp>
#include <motor/ECS.hpp>
#include <motor/Components3D.hpp>
#include <motor/Camera3D.hpp>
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

struct Region
{
    int left;
    int top;
    int right;
    int bottom;
};

constexpr unsigned char boxRed = 70;
constexpr unsigned char boxGreen = 180;
constexpr unsigned char boxBlue = 90;
constexpr unsigned char floorRed = 110;
constexpr unsigned char floorGreen = 150;
constexpr unsigned char floorBlue = 100;

bool isColor(const Image& image, int x, int y, unsigned char r,
             unsigned char g, unsigned char b)
{
    const auto i = static_cast<std::size_t>((y * image.width + x) * 4);
    return std::abs(static_cast<int>(image.pixels[i]) - r) <= 2 &&
           std::abs(static_cast<int>(image.pixels[i + 1]) - g) <= 2 &&
           std::abs(static_cast<int>(image.pixels[i + 2]) - b) <= 2;
}

Image renderWorld(motor::Engine& engine, const motor::ECS<>& world,
                  motor::MeshHandle box, const motor::CTransform3D& directTransform)
{
    auto& renderer = engine.renderer3D();
    motor::Camera3D camera;
    camera.setPosition({0.0f, 3.0f, 2.0f});
    camera.lookAt({0.0f, 0.0f, -5.0f});
    renderer.setCamera(camera);
    engine.beginFrame({17, 29, 43, 255});
    renderer.beginPass();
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
                       unsigned char b, Region region)
{
    std::size_t result = 0;
    for (int y = region.top; y < region.bottom; ++y)
        for (int x = region.left; x < region.right; ++x)
            if (isColor(image, x, y, r, g, b)) ++result;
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
            if (isColor(image, x, y, r, g, b))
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
    test::require(box.value != plane.value,
                  "box and plane must have distinct mesh handles");
    test::require(renderer.createBox().value == box.value,
                  "repeated box creation must return the cached mesh handle");
    test::require(renderer.createPlane().value == plane.value,
                  "repeated plane creation must return the cached mesh handle");

    motor::ECS<> world;
    motor::CTransform3D directTransform;
    directTransform.position = {0.0f, 0.5f, -5.0f};
    const auto ground = world.addEntity();
    motor::CTransform3D groundTransform;
    groundTransform.position = {0.0f, 0.0f, -5.0f};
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

    const auto initial = renderWorld(engine, world, box, directTransform);
    const Region fullImage{0, 0, initial.width, initial.height};
    const Region leftSearch{0, 0, initial.width * 5 / 12, initial.height};
    const Region directSearch{initial.width * 5 / 12, 0, initial.width * 7 / 12,
                              initial.height};
    const Region rightSearch{initial.width * 7 / 12, 0, initial.width, initial.height};
    test::require(countColor(initial, floorRed, floorGreen, floorBlue,
                             fullImage) > 100,
                  "ECS plane did not render with its transformed size");
    const int leftCenter = colorCenterX(initial, boxRed, boxGreen, boxBlue,
                                        leftSearch.left, leftSearch.right);
    const int directCenter = colorCenterX(initial, boxRed, boxGreen, boxBlue,
                                          directSearch.left, directSearch.right);
    const int rightCenter = colorCenterX(initial, boxRed, boxGreen, boxBlue,
                                         rightSearch.left, rightSearch.right);
    test::require(leftCenter >= 0 && directCenter >= 0 && rightCenter >= 0 &&
                      leftCenter < directCenter && directCenter < rightCenter,
                  "direct and ECS boxes did not occupy their independent positions");
    const Region leftRegion{leftCenter - 10, 0, leftCenter + 11, initial.height};
    const Region directRegion{directCenter - 10, 0, directCenter + 11, initial.height};
    const Region rightRegion{rightCenter - 10, 0, rightCenter + 11, initial.height};

    // At ground level, the floor must be visible immediately below each box's
    // green front face. A gap here means the box is floating above the plane.
    const auto touchesFloor = [&](Region region) {
        int lowestBoxY = initial.height;
        for (int y = 0; y < initial.height; ++y)
            for (int x = region.left; x < region.right; ++x)
                if (isColor(initial, x, y, boxRed, boxGreen, boxBlue))
                    lowestBoxY = std::min(lowestBoxY, y);
        if (lowestBoxY == initial.height) return false;
        const int adjacentFloorY = lowestBoxY - 1;
        if (adjacentFloorY < 0) return false;
        for (int x = region.left; x < region.right; ++x)
            if (isColor(initial, x, adjacentFloorY, floorRed, floorGreen, floorBlue))
                return true;
        return false;
    };
    test::require(touchesFloor(leftRegion) && touchesFloor(directRegion) &&
                      touchesFloor(rightRegion),
                  "one or more boxes do not meet the ECS floor in the rendered image");
    const auto bottomY = [](const motor::CTransform3D& transform) {
        return transform.position.y - 0.5f * std::abs(transform.scale.y);
    };
    const auto meetsGround = [&](const motor::CTransform3D& transform) {
        return std::abs(bottomY(transform) - groundTransform.position.y) <= 0.0001f;
    };
    test::require(meetsGround(directTransform) && meetsGround(leftTransform) &&
                      meetsGround(rightTransform),
                  "direct and ECS box bottoms are not at the transformed ground height");

    world.getComponent<motor::CTransform3D>(rightBox).position.x = 2.4f;
    const auto moved = renderWorld(engine, world, box, directTransform);
    test::require(meetsGround(world.getComponent<motor::CTransform3D>(rightBox)),
                  "moving an ECS box changed its floor contact");
    const int unmovedLeftCenter = colorCenterX(moved, boxRed, boxGreen, boxBlue,
                                               leftRegion.left, leftRegion.right);
    const int movedRightCenter = colorCenterX(moved, boxRed, boxGreen, boxBlue,
                                              rightSearch.left, rightSearch.right);
    const int stillDirectCenter = colorCenterX(moved, boxRed, boxGreen, boxBlue,
                                               directRegion.left, directRegion.right);
    test::require(movedRightCenter > rightCenter &&
                      std::abs(unmovedLeftCenter - leftCenter) <= 1 &&
                      std::abs(stillDirectCenter - directCenter) <= 1,
                  "changing one ECS transform did not move only that instance");

    world.removeEntity(leftBox);
    const auto removed = renderWorld(engine, world, box, directTransform);
    test::require(countColor(removed, boxRed, boxGreen, boxBlue, leftRegion) == 0 &&
                      countColor(removed, boxRed, boxGreen, boxBlue, directRegion) > 0 &&
                      countColor(removed, boxRed, boxGreen, boxBlue, rightSearch) > 0,
                  "removed ECS entity remained or unrelated boxes disappeared");
}
