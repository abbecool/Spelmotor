#include <motor/Engine.hpp>

#include <glad/glad.h>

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
void require(bool condition, const char* message)
{
    if (!condition)
        throw std::runtime_error(message);
}

void requireDepthState(bool enabled, GLint function, GLboolean write,
                       GLdouble clearDepth, bool scissor)
{
    require((glIsEnabled(GL_DEPTH_TEST) == GL_TRUE) == enabled,
            "3D pass depth-test state mismatch");
    GLint actualFunction = 0;
    GLboolean actualWrite = GL_FALSE;
    GLdouble actualClear = 0;
    glGetIntegerv(GL_DEPTH_FUNC, &actualFunction);
    glGetBooleanv(GL_DEPTH_WRITEMASK, &actualWrite);
    glGetDoublev(GL_DEPTH_CLEAR_VALUE, &actualClear);
    require(actualFunction == function, "3D pass depth-function mismatch");
    require(actualWrite == write, "3D pass depth-write mismatch");
    require(std::abs(actualClear - clearDepth) < 0.00001,
            "3D pass clear-depth mismatch");
    require((glIsEnabled(GL_SCISSOR_TEST) == GL_TRUE) == scissor,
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
    require(std::equal(std::begin(viewportBefore), std::end(viewportBefore),
                       std::begin(viewportDuring)),
            "3D pass changed the drawable viewport");
    requireDepthState(true, GL_LESS, GL_TRUE, 1.0, false);
    pass.endPass();

    GLint viewportAfter[4]{};
    glGetIntegerv(GL_VIEWPORT, viewportAfter);
    require(std::equal(std::begin(viewportBefore), std::end(viewportBefore),
                       std::begin(viewportAfter)),
            "3D pass did not restore the viewport");
    requireDepthState(true, GL_GREATER, GL_FALSE, 0.37, true);

    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_DEPTH_TEST);
    glViewport(0, 0, 160, 120);
    const auto withoutPass = drawFrame(engine, false);
    const auto withPass = drawFrame(engine, true);
    require(withoutPass == withPass,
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
    require(rejected, "SDL renderer did not clearly reject 3D access");
}
