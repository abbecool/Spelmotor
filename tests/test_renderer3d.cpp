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
                       GLdouble clearDepth, bool scissor)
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
}

std::vector<unsigned char> drawFrame(motor::Engine& engine, bool withPass)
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

    std::vector<unsigned char> pixels(160 * 120 * 4);
    glReadBuffer(GL_FRONT);
    glReadPixels(0, 0, 160, 120, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
    return pixels;
}

std::vector<unsigned char> drawBoxes(motor::Engine& engine,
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
    int width = 0;
    int height = 0;
    SDL_GetWindowSizeInPixels(SDL_GL_GetCurrentWindow(), &width, &height);
    std::vector<unsigned char> pixels(static_cast<std::size_t>(width * height * 4));
    glReadBuffer(GL_BACK);
    glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
    engine.endFrame();
    return pixels;
}

std::size_t countColor(const std::vector<unsigned char>& pixels,
                       unsigned char r, unsigned char g, unsigned char b)
{
    std::size_t count = 0;
    for (std::size_t i = 0; i + 3 < pixels.size(); i += 4)
    {
        if (std::abs(static_cast<int>(pixels[i]) - r) <= 2 &&
            std::abs(static_cast<int>(pixels[i + 1]) - g) <= 2 &&
            std::abs(static_cast<int>(pixels[i + 2]) - b) <= 2)
            ++count;
    }
    return count;
}

std::pair<int, int> colorBounds(const std::vector<unsigned char>& pixels,
                                int width, int height,
                                unsigned char r, unsigned char g, unsigned char b)
{
    int top = height;
    int bottom = -1;
    for (int y = 0; y < height; ++y)
        for (int x = 0; x < width; ++x)
        {
            const auto i = static_cast<std::size_t>((y * width + x) * 4);
            if (std::abs(static_cast<int>(pixels[i]) - r) <= 2 &&
                std::abs(static_cast<int>(pixels[i + 1]) - g) <= 2 &&
                std::abs(static_cast<int>(pixels[i + 2]) - b) <= 2)
            {
                top = std::min(top, y);
                bottom = std::max(bottom, y);
            }
        }
    return {top, bottom};
}

std::size_t countColorX(const std::vector<unsigned char>& pixels, int width,
                        int height, int left, int right,
                        unsigned char r, unsigned char g, unsigned char b)
{
    std::size_t count = 0;
    for (int y = 0; y < height; ++y)
        for (int x = left; x < right; ++x)
        {
            const auto i = static_cast<std::size_t>((y * width + x) * 4);
            if (std::abs(static_cast<int>(pixels[i]) - r) <= 2 &&
                std::abs(static_cast<int>(pixels[i + 1]) - g) <= 2 &&
                std::abs(static_cast<int>(pixels[i + 2]) - b) <= 2)
                ++count;
        }
    return count;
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
    test::require(countColor(twoBoxes, 70, 180, 90) > 40,
                  "direct 3D draw did not show the box's green face");
    test::require(countColor(twoBoxes, 220, 180, 60) > 10,
                  "direct 3D draw did not show the box's yellow face");
    test::require(countColorX(twoBoxes, 160, 120, 0, 80, 70, 180, 90) > 10 &&
                      countColorX(twoBoxes, 160, 120, 80, 160, 70, 180, 90) > 10,
                  "two direct transforms did not render separate box instances");
    const auto originalGreen = countColor(twoBoxes, 70, 180, 90);
    const auto firstBounds = colorBounds(twoBoxes, 160, 120, 70, 180, 90);
    test::require(firstBounds.second - firstBounds.first > 5,
                  "direct 3D draw did not produce a measurable face");
    camera.setPosition({0.7f, 0.0f, 0.0f});
    const auto movedCamera = drawBoxes(engine, pass, box, camera);
    test::require(countColor(movedCamera, 70, 180, 90) != originalGreen,
                  "moving Camera3D did not change the rendered view");

    camera.setPosition({});
    engine.window().setWindowSize(320, 160);
    SDL_Delay(100);
    int resizedWidth = 0;
    int resizedHeight = 0;
    SDL_GetWindowSizeInPixels(SDL_GL_GetCurrentWindow(), &resizedWidth, &resizedHeight);
    const auto resized = drawBoxes(engine, pass, box, camera);
    test::require(resized.size() == static_cast<std::size_t>(resizedWidth * resizedHeight * 4),
                  "3D resize readback did not match the drawable proportions");
    const auto resizedRed = colorBounds(resized, resizedWidth, resizedHeight,
                                        70, 180, 90);
    const float oldHeightRatio = static_cast<float>(firstBounds.second - firstBounds.first) / 120.0f;
    const float newHeightRatio = static_cast<float>(resizedRed.second - resizedRed.first) /
                                 static_cast<float>(resizedHeight);
    test::require(std::abs(oldHeightRatio - newHeightRatio) < 0.06f,
                  "3D camera projection did not preserve vertical proportions after resize");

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
    requireDepthState(true, GL_LESS, GL_TRUE, 1.0, false);
    pass.endPass();

    GLint viewportAfter[4]{};
    glGetIntegerv(GL_VIEWPORT, viewportAfter);
    test::require(std::equal(std::begin(viewportBefore), std::end(viewportBefore),
                       std::begin(viewportAfter)),
            "3D pass did not restore the viewport");
    requireDepthState(true, GL_GREATER, GL_FALSE, 0.37, true);

    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_DEPTH_TEST);
    glViewport(0, 0, 160, 120);
    const auto withoutPass = drawFrame(engine, false);
    const auto withPass = drawFrame(engine, true);
    test::require(withoutPass == withPass,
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
