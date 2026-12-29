#include <motor/Engine.hpp>

#include <stdexcept>
#include <string>

static_assert(requires(motor::Engine& engine) {
    engine.renderer3D().beginPass();
    engine.renderer3D().endPass();
});

int main()
{
    motor::EngineConfig config;
    config.title = "motor 3D pass smoke test";
    config.driver = motor::RenderDriver::OpenGL;
    config.framerate = 0;
    motor::Engine engine(config);

    engine.beginFrame();
    engine.renderer().fillRect({0, 0, 16, 16}, {255, 0, 0, 255});
    engine.renderer3D().beginPass();
    engine.renderer3D().endPass();
    engine.renderer().fillRect({16, 0, 16, 16}, {0, 255, 0, 255});
    engine.endFrame();

    // The existing 2D-only frame path still reaches its single presentation.
    engine.beginFrame();
    engine.renderer().fillRect({0, 0, 16, 16}, {0, 0, 255, 255});
    engine.endFrame();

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
    if (!rejected)
        throw std::runtime_error("SDL renderer did not clearly reject 3D access");
}
