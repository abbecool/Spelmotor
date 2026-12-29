#include "SpectatorControls.hpp"

#include <motor/Components3D.hpp>
#include <motor/ECS.hpp>
#include <motor/Engine.hpp>
#include <motor/RenderDriver.hpp>
#include <motor/render3d/WorldSubmission3D.hpp>

namespace
{
void addMesh(motor::ECS<>& world, motor::MeshHandle mesh, motor::Vec3 position,
             motor::Vec3 scale)
{
    const auto entity = world.addEntity();
    motor::CTransform3D transform;
    transform.position = position;
    transform.scale = scale;
    world.addComponent<motor::CTransform3D>(entity, transform);
    world.addComponent<motor::CMesh>(entity, mesh);
}
} // namespace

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

    addMesh(world, plane, {0.0f, 0.0f, 0.0f}, {60.0f, 1.0f, 60.0f});
    addMesh(world, box, {-4.0f, 0.6f, -5.0f}, {1.2f, 1.2f, 1.2f});
    addMesh(world, box, {-1.0f, 1.0f, -7.0f}, {1.8f, 2.0f, 1.4f});
    addMesh(world, box, {2.3f, 0.7f, -4.5f}, {1.4f, 1.4f, 1.4f});
    addMesh(world, box, {5.0f, 1.2f, -9.0f}, {2.2f, 2.4f, 1.4f});
    addMesh(world, box, {-6.0f, 2.2f, -12.0f}, {2.0f, 0.8f, 4.0f});
    addMesh(world, box, {0.0f, 3.2f, -14.0f}, {4.0f, 0.7f, 2.0f});
    addMesh(world, box, {6.0f, 2.8f, -16.0f}, {3.0f, 0.7f, 3.0f});
    addMesh(world, box, {-3.5f, 1.0f, -20.0f}, {2.0f, 2.0f, 2.0f});
    addMesh(world, box, {3.8f, 1.4f, -23.0f}, {1.3f, 2.8f, 1.3f});
    addMesh(world, box, {0.0f, 0.6f, -28.0f}, {1.2f, 1.2f, 1.2f});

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
