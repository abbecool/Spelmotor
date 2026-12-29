#include <motor/Window.hpp>

#include <SDL3/SDL.h>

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

void pushKey(SDL_Keycode key, bool down)
{
    SDL_Event event{};
    event.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
    event.key.key = key;
    event.key.down = down;
    require(SDL_PushEvent(&event), "could not push key event");
}

void expectTransition(motor::Window& window, motor::InputEvent::Type type,
                      motor::InputCode code)
{
    for (int attempt = 0; attempt < 32; ++attempt)
    {
        const auto event = window.pollEvent();
        if (event && event->type == type && event->code == code)
        {
            return;
        }
    }
    throw std::runtime_error("SDL key event did not produce the expected public transition");
}

void testVerticalMovementKeys()
{
    motor::Window window("input test", 320, 240);

    // Queue each press and release before polling, so receiving a press proves
    // that the window event loop preserves the corresponding release as well.
    pushKey(SDLK_SPACE, true);
    pushKey(SDLK_SPACE, false);
    pushKey(SDLK_LSHIFT, true);
    pushKey(SDLK_LSHIFT, false);
    pushKey(SDLK_RSHIFT, true);
    pushKey(SDLK_RSHIFT, false);

    using Type = motor::InputEvent::Type;
    expectTransition(window, Type::Press, motor::InputCode::Space);
    expectTransition(window, Type::Release, motor::InputCode::Space);
    expectTransition(window, Type::Press, motor::InputCode::LeftShift);
    expectTransition(window, Type::Release, motor::InputCode::LeftShift);
    expectTransition(window, Type::Press, motor::InputCode::RightShift);
    expectTransition(window, Type::Release, motor::InputCode::RightShift);
}

void testExistingBindingStillWorks()
{
    motor::Window window("existing binding test", 320, 240);
    pushKey(SDLK_W, true);
    pushKey(SDLK_W, false);

    using Type = motor::InputEvent::Type;
    expectTransition(window, Type::Press, motor::InputCode::W);
    expectTransition(window, Type::Release, motor::InputCode::W);
}
} // namespace

int main()
{
    try
    {
        testVerticalMovementKeys();
        testExistingBindingStillWorks();
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return 0;
}
