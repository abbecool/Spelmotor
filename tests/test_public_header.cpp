#include <motor/Motor.hpp>

#include <type_traits>

struct DrawTarget
{
    void draw(motor::MeshHandle, const motor::Mat4&) {}
};

int main()
{
    static_assert(std::is_same_v<decltype(motor::InputEvent::type), motor::InputEvent::Type>);
    using BeginFrame = void (motor::Engine::*)(motor::Color);
    using Capture = void (motor::Window::*)(bool);
    using Renderer = motor::Renderer3D& (motor::Engine::*)();
    [[maybe_unused]] BeginFrame beginFrame = &motor::Engine::beginFrame;
    [[maybe_unused]] Capture capture = &motor::Window::setMouseCapture;
    [[maybe_unused]] Renderer renderer = &motor::Engine::renderer3D;

    motor::ECS<> world;
    using CharacterMovementUpdate = void (*)(motor::ECS<>&,
                                             const motor::Heightfield&,
                                             float,
                                             float,
                                             motor::Vec3);
    [[maybe_unused]] auto movement = static_cast<CharacterMovementUpdate>(
        &motor::updateHeightfieldCharacterMovement<>);
    motor::CCharacterMovement3D characterMovement;
    characterMovement.input = {1.0f, 0.0f};
    const auto entity = world.addEntity();
    world.addComponent<motor::CTransform3D>(entity, motor::CTransform3D{});
    world.addComponent<motor::CMesh>(entity, motor::CMesh{motor::MeshHandle{7}});
    DrawTarget target;
    motor::submitWorld3D(world, target);
    motor::Camera3D camera;
    camera.lookAt({0.0f, 0.0f, -1.0f});
    return camera.projectionMatrix(800, 600)(3, 2) == -1.0f ? 0 : 1;
}
