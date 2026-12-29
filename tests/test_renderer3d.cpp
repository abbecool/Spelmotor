#include <motor/Engine.hpp>
#include <motor/Camera3D.hpp>
#include <motor/Components3D.hpp>
#include "test_require.hpp"

#include <glad/glad.h>
#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <stdexcept>
#include <string>
#include <vector>

static_assert(requires(motor::Engine& engine) {
    engine.renderer3D().beginPass();
    engine.renderer3D().endPass();
});

namespace
{
void requireDepthState(bool enabled, GLint function, GLboolean write,
                       GLdouble clearDepth, bool scissor, bool cull, bool blend)
{
    test::require((glIsEnabled(GL_DEPTH_TEST) == GL_TRUE) == enabled,
            "3D pass depth-test state mismatch");
    GLint actualFunction = 0;
    GLboolean actualWrite = GL_FALSE;
    GLdouble actualClear = 0;
    glGetIntegerv(GL_DEPTH_FUNC, &actualFunction);
    glGetBooleanv(GL_DEPTH_WRITEMASK, &actualWrite);
    glGetDoublev(GL_DEPTH_CLEAR_VALUE, &actualClear);
    test::require(actualFunction == function, "3D pass depth-function mismatch");
    test::require(actualWrite == write, "3D pass depth-write mismatch");
    test::require(std::abs(actualClear - clearDepth) < 0.00001,
            "3D pass clear-depth mismatch");
    test::require((glIsEnabled(GL_SCISSOR_TEST) == GL_TRUE) == scissor,
            "3D pass scissor-state mismatch");
    test::require((glIsEnabled(GL_CULL_FACE) == GL_TRUE) == cull,
            "3D pass cull-state mismatch");
    test::require((glIsEnabled(GL_BLEND) == GL_TRUE) == blend,
            "3D pass blend-state mismatch");
}

struct Image
{
    int width;
    int height;
    std::vector<unsigned char> pixels;
};

std::pair<int, int> drawableSize()
{
    int width = 0;
    int height = 0;
    SDL_GetWindowSizeInPixels(SDL_GL_GetCurrentWindow(), &width, &height);
    return {width, height};
}

Image readPixels(int width, int height, GLenum buffer)
{
    Image image{width, height,
                std::vector<unsigned char>(static_cast<std::size_t>(width) *
                                           static_cast<std::size_t>(height) * 4)};
    glReadBuffer(buffer);
    glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE,
                 image.pixels.data());
    return image;
}

Image drawFrame(motor::Engine& engine, bool withPass)
{
    engine.beginFrame({17, 29, 43, 255});
    if (withPass)
    {
        engine.renderer3D().beginPass();
        engine.renderer3D().endPass();
    }
    engine.renderer().fillRect({8, 8, 80, 60}, {220, 40, 90, 255});
    engine.renderer().fillRect({95, 10, 30, 45}, {30, 200, 80, 255});
    engine.endFrame();

    const auto [width, height] = drawableSize();
    return readPixels(width, height, GL_FRONT);
}

Image drawBoxes(motor::Engine& engine,
                                     motor::Renderer3D& renderer,
                                     motor::MeshHandle box,
                                     const motor::Camera3D& camera)
{
    renderer.setCamera(camera);
    engine.beginFrame({17, 29, 43, 255});
    renderer.beginPass();
    renderer.draw(box, motor::Mat4::translation({-0.8f, 0.0f, -3.0f}));
    motor::CTransform3D transform;
    transform.position = {0.8f, 0.0f, -4.0f};
    transform.rotation = motor::Quaternion::fromAxisAngleDegrees(
        {0.0f, 1.0f, 0.0f}, 28.0f);
    renderer.draw(box, transform);
    renderer.endPass();
    const auto [width, height] = drawableSize();
    auto image = readPixels(width, height, GL_BACK);
    engine.endFrame();
    return image;
}

Image drawOverlappingBoxes(motor::Engine& engine, motor::Renderer3D& renderer,
                           motor::MeshHandle box, const motor::Camera3D& camera,
                           bool nearFirst, bool overlay)
{
    renderer.setCamera(camera);
    engine.beginFrame({17, 29, 43, 255});
    renderer.beginPass();
    motor::CTransform3D nearBox;
    nearBox.position = {0.0f, 0.0f, -2.0f};
    nearBox.scale = {0.8f, 0.8f, 0.8f};
    nearBox.rotation = motor::Quaternion::fromAxisAngleDegrees(
        {0.0f, 1.0f, 0.0f}, 180.0f);
    motor::CTransform3D farBox;
    farBox.position = {0.0f, 0.0f, -4.0f};
    farBox.scale = {2.0f, 2.0f, 2.0f};
    if (nearFirst)
    {
        renderer.draw(box, nearBox);
        renderer.draw(box, farBox);
    }
    else
    {
        renderer.draw(box, farBox);
        renderer.draw(box, nearBox);
    }
    renderer.endPass();
    if (overlay)
    {
        engine.renderer().fillRect({68, 48, 24, 24}, {240, 40, 210, 255});
        // Switching render space flushes the screen-space overlay before swap.
        engine.renderer().fillWorldRect({0.0f, 0.0f, 0.01f, 0.01f},
                                        {0, 0, 0, 0});
    }
    const auto [width, height] = drawableSize();
    auto image = readPixels(width, height, GL_BACK);
    engine.endFrame();
    return image;
}

struct Rgb { unsigned char r, g, b; };

bool matches(const unsigned char* pixel, Rgb color)
{
    return std::abs(static_cast<int>(pixel[0]) - color.r) <= 2 &&
           std::abs(static_cast<int>(pixel[1]) - color.g) <= 2 &&
           std::abs(static_cast<int>(pixel[2]) - color.b) <= 2;
}

std::size_t countColor(const Image& image, Rgb color)
{
    std::size_t count = 0;
    for (std::size_t i = 0; i + 3 < image.pixels.size(); i += 4)
    {
        if (matches(image.pixels.data() + i, color))
            ++count;
    }
    return count;
}

struct Bounds { int left, top, right, bottom; };

Bounds colorBounds(const Image& image, Rgb color)
{
    Bounds bounds{image.width, image.height, -1, -1};
    for (int y = 0; y < image.height; ++y)
        for (int x = 0; x < image.width; ++x)
        {
            const auto i = static_cast<std::size_t>((y * image.width + x) * 4);
            if (matches(image.pixels.data() + i, color))
            {
                bounds.left = std::min(bounds.left, x);
                bounds.top = std::min(bounds.top, y);
                bounds.right = std::max(bounds.right, x);
                bounds.bottom = std::max(bounds.bottom, y);
            }
        }
    return bounds;
}

Bounds colorBounds(const Image& image, Rgb color, int left, int right)
{
    Bounds bounds{right, image.height, -1, -1};
    for (int y = 0; y < image.height; ++y)
        for (int x = left; x < right; ++x)
        {
            const auto i = static_cast<std::size_t>((y * image.width + x) * 4);
            if (matches(image.pixels.data() + i, color))
            {
                bounds.left = std::min(bounds.left, x);
                bounds.top = std::min(bounds.top, y);
                bounds.right = std::max(bounds.right, x);
                bounds.bottom = std::max(bounds.bottom, y);
            }
        }
    return bounds;
}
} // namespace

int main()
{
    motor::EngineConfig config;
    config.title = "motor 3D pass smoke test";
    config.width = 160;
    config.height = 120;
    config.driver = motor::RenderDriver::OpenGL;
    config.framerate = 0;
    motor::Engine engine(config);
    auto& pass = engine.renderer3D();

    const auto box = pass.createBox();
    motor::Camera3D camera;
    const auto twoBoxes = drawBoxes(engine, pass, box, camera);
    constexpr Rgb green{70, 180, 90};
    constexpr Rgb yellow{220, 180, 60};
    test::require(countColor(twoBoxes, green) > 40,
                  "direct 3D draw did not show the box's green face");
    test::require(countColor(twoBoxes, yellow) > 10,
                  "direct 3D draw did not show the box's yellow face");
    const auto initialLeft = colorBounds(twoBoxes, green, 0, twoBoxes.width / 2);
    const auto initialRight = colorBounds(twoBoxes, green, twoBoxes.width / 2,
                                          twoBoxes.width);
    test::require(initialLeft.right >= initialLeft.left &&
                      initialRight.right >= initialRight.left,
                  "two direct transforms did not render separate box instances");
    const int initialGreenCenterX = (initialLeft.left + initialLeft.right) / 2;
    const int initialGreenCenterY = (initialLeft.top + initialLeft.bottom) / 2;
    test::require(initialLeft.bottom - initialLeft.top > 5 &&
                      initialLeft.right - initialLeft.left > 5,
                  "direct 3D draw did not produce a measurable face");
    camera.setPosition({0.7f, 0.0f, 0.0f});
    const auto movedCamera = drawBoxes(engine, pass, box, camera);
    const auto movedBounds = colorBounds(movedCamera, green);
    test::require((movedBounds.left + movedBounds.right) / 2 != initialGreenCenterX ||
                      (movedBounds.top + movedBounds.bottom) / 2 != initialGreenCenterY,
                  "moving Camera3D did not shift the rendered box bounds");

    camera.setPosition({});
    const auto nearFirst = drawOverlappingBoxes(engine, pass, box, camera, true, false);
    const auto farFirst = drawOverlappingBoxes(engine, pass, box, camera, false, false);
    const auto overlaid = drawOverlappingBoxes(engine, pass, box, camera, false, true);
    constexpr Rgb overlayColor{240, 40, 210};
    const auto center = static_cast<std::size_t>((nearFirst.height / 2 * nearFirst.width +
                                                  nearFirst.width / 2) * 4);
    test::require(matches(nearFirst.pixels.data() + center, {220, 70, 70}),
                  "near red surface did not hide the far green surface when drawn first");
    test::require(matches(farFirst.pixels.data() + center, {220, 70, 70}),
                  "near red surface did not hide the far green surface when drawn last");
    test::require(countColor(overlaid, overlayColor) > 100,
                  "2D overlay was not visible over the depth-tested world");
    camera.setPosition({0.8f, 0.0f, 0.0f});
    const auto cameraMovedAfterOverlap = drawOverlappingBoxes(
        engine, pass, box, camera, false, false);
    const auto movedCenter = static_cast<std::size_t>(
        (cameraMovedAfterOverlap.height / 2 * cameraMovedAfterOverlap.width +
         cameraMovedAfterOverlap.width / 2) * 4);
    test::require(matches(cameraMovedAfterOverlap.pixels.data() + movedCenter,
                          {70, 180, 90}),
                  "depth buffer was not cleared after moving Camera3D between frames");

    camera.setPosition({});
    engine.window().setWindowSize(320, 160);
    test::require(SDL_SyncWindow(SDL_GL_GetCurrentWindow()),
                  "SDL could not synchronize the resized drawable");
    const auto resized = drawBoxes(engine, pass, box, camera);
    test::require(resized.width != twoBoxes.width || resized.height != twoBoxes.height,
                  "window resize did not change the drawable pixel size");
    test::require(resized.pixels.size() == static_cast<std::size_t>(resized.width) *
                      static_cast<std::size_t>(resized.height) * 4,
                  "3D resize readback did not match the drawable proportions");
    const auto resizedGreen = colorBounds(resized, green, 0, resized.width / 2);
    const float initialAspect = static_cast<float>(twoBoxes.width) / twoBoxes.height;
    const float resizedAspect = static_cast<float>(resized.width) / resized.height;
    test::require(std::abs(initialAspect - resizedAspect) > 0.5f,
                  "resize did not change the drawable aspect ratio enough to test projection");
    const auto faceRatio = [](const Bounds& b) {
        return static_cast<float>(b.right - b.left + 1) /
               static_cast<float>(b.bottom - b.top + 1);
    };
    test::require(std::abs(faceRatio(resizedGreen) - 1.0f) < 0.12f,
                  "green front face was distorted from square after resize");

    glViewport(7, 9, 101, 77);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_GREATER);
    glDepthMask(GL_FALSE);
    glClearDepth(0.37);
    glEnable(GL_SCISSOR_TEST);
    GLint viewportBefore[4]{};
    glGetIntegerv(GL_VIEWPORT, viewportBefore);

    pass.beginPass();
    GLint viewportDuring[4]{};
    glGetIntegerv(GL_VIEWPORT, viewportDuring);
    test::require(std::equal(std::begin(viewportBefore), std::end(viewportBefore),
                       std::begin(viewportDuring)),
            "3D pass changed the drawable viewport");
    requireDepthState(true, GL_LESS, GL_TRUE, 1.0, false, false, true);
    pass.endPass();

    GLint viewportAfter[4]{};
    glGetIntegerv(GL_VIEWPORT, viewportAfter);
    test::require(std::equal(std::begin(viewportBefore), std::end(viewportBefore),
                       std::begin(viewportAfter)),
            "3D pass did not restore the viewport");
    requireDepthState(true, GL_GREATER, GL_FALSE, 0.37, true, false, true);

    glViewport(11, 13, 79, 61);
    glDisable(GL_DEPTH_TEST);
    glDepthFunc(GL_ALWAYS);
    glDepthMask(GL_FALSE);
    glClearDepth(0.61);
    glDisable(GL_SCISSOR_TEST);
    glEnable(GL_CULL_FACE);
    glDisable(GL_BLEND);
    glGetIntegerv(GL_VIEWPORT, viewportBefore);
    pass.beginPass();
    glGetIntegerv(GL_VIEWPORT, viewportDuring);
    test::require(std::equal(std::begin(viewportBefore), std::end(viewportBefore),
                       std::begin(viewportDuring)),
            "3D pass changed viewport while prior depth testing was disabled");
    requireDepthState(true, GL_LESS, GL_TRUE, 1.0, false, false, false);
    pass.endPass();
    glGetIntegerv(GL_VIEWPORT, viewportAfter);
    test::require(std::equal(std::begin(viewportBefore), std::end(viewportBefore),
                       std::begin(viewportAfter)),
            "3D pass did not restore viewport while prior depth testing was disabled");
    requireDepthState(false, GL_ALWAYS, GL_FALSE, 0.61, false, true, false);

    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glDepthFunc(GL_LESS);
    glDepthMask(GL_TRUE);
    glClearDepth(1.0);
    const auto [drawableWidth, drawableHeight] = drawableSize();
    glViewport(0, 0, drawableWidth, drawableHeight);
    const auto withoutPass = drawFrame(engine, false);
    const auto withPass = drawFrame(engine, true);
    test::require(withoutPass.pixels == withPass.pixels,
            "empty 3D pass changed rendered 2D pixels");

    motor::EngineConfig sdlConfig;
    sdlConfig.driver = motor::RenderDriver::SDLRenderer;
    sdlConfig.framerate = 0;
    motor::Engine sdlEngine(sdlConfig);
    bool rejected = false;
    try
    {
        (void)sdlEngine.renderer3D();
    }
    catch (const std::runtime_error& error)
    {
        rejected = std::string(error.what()).find("select the OpenGL driver") !=
                   std::string::npos;
    }
    test::require(rejected, "SDL renderer did not clearly reject 3D access");
}
