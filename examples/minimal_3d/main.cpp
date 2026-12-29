#include "Spectator.hpp"

#include <motor/ECS.hpp>
#include <motor/Engine.hpp>
#include <motor/RenderDriver.hpp>
#include <motor/render3d/WorldSubmission3D.hpp>

int main()
{
    motor::EngineConfig config;
    config.title = "motor minimal 3D Game";
    config.width = 960;
    config.height = 600;
    config.driver = motor::RenderDriver::OpenGL;
    motor::Engine game(config);

    motor::ECS<> world;
    auto& renderer = game.renderer3D();
    const auto box = renderer.createBox();
    const auto plane = renderer.createPlane();
    example3d::populateWorld(world, box, plane);

    example3d::SpectatorControls spectator;
    bool running = true;
    while (running)
    {
        while (const auto event = game.window().pollEvent())
        {
            if (event->type == motor::InputEvent::Type::Quit)
            {
                running = false;
                continue;
            }
            const bool captureChanged = spectator.handle(*event);
            if (captureChanged)
                game.window().setMouseCapture(spectator.captured());
        }

        game.beginFrame({91, 174, 218, 255});
        spectator.update(game.deltaSeconds());
        renderer.beginPass();
        renderer.setCamera(spectator.camera());
        motor::submitWorld3D(world, renderer);
        renderer.endPass();
        game.endFrame();
    }
    return 0;
}
