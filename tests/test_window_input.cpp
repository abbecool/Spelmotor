#include <motor/Window.hpp>

#include <SDL3/SDL.h>
#include "test_require.hpp"

#include <iostream>
#include <stdexcept>

namespace
{
void testInputEventTypeValuesStayCompatible()
{
    using Type = motor::InputEvent::Type;
    test::require(static_cast<int>(Type::Wheel) == 3,
                  "Wheel input event value changed from its public compatibility value");
    test::require(static_cast<int>(Type::Quit) == 4,
                  "Quit input event value changed from its public compatibility value");
}

void pushKey(SDL_Keycode key, bool down)
{
    SDL_Event event{};
    event.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
    event.key.key = key;
    event.key.down = down;
    test::require(SDL_PushEvent(&event), "could not push key event");
}

motor::InputEvent expectTransition(motor::Window& window,
                                   motor::InputEvent::Type type,
                                   motor::InputCode code)
{
    for (int attempt = 0; attempt < 32; ++attempt)
    {
        const auto event = window.pollEvent();
        if (event && event->type == type && event->code == code)
            return *event;
    }
    throw std::runtime_error("SDL key event did not produce the expected public transition");
}

struct TestGameMovement
{
    bool spaceHeld = false;
    bool leftShiftHeld = false;
    bool rightShiftHeld = false;

    void consume(const motor::InputEvent& event)
    {
        const bool held = event.type == motor::InputEvent::Type::Press;
        if (event.code == motor::InputCode::Space)
            spaceHeld = held;
        else if (event.code == motor::InputCode::LeftShift)
            leftShiftHeld = held;
        else if (event.code == motor::InputCode::RightShift)
            rightShiftHeld = held;
    }

    int verticalSpeed() const
    {
        return static_cast<int>(spaceHeld || leftShiftHeld || rightShiftHeld);
    }
};

void testVerticalMovementKeys()
{
    motor::Window window("input test", 320, 240);
    pushKey(SDLK_SPACE, true);
    pushKey(SDLK_SPACE, false);
    pushKey(SDLK_LSHIFT, true);
    pushKey(SDLK_LSHIFT, false);
    pushKey(SDLK_RSHIFT, true);
    pushKey(SDLK_RSHIFT, false);

    TestGameMovement game;
    const motor::InputCode codes[] = {motor::InputCode::Space,
                                      motor::InputCode::LeftShift,
                                      motor::InputCode::RightShift};
    for (const auto code : codes)
    {
        const auto press = expectTransition(window, motor::InputEvent::Type::Press, code);
        game.consume(press);
        test::require(game.verticalSpeed() == 1,
                      "vertical movement key press did not start movement");

        const auto release = expectTransition(window, motor::InputEvent::Type::Release, code);
        game.consume(release);
        test::require(game.verticalSpeed() == 0,
                      "vertical movement continued after key release");
    }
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
        testInputEventTypeValuesStayCompatible();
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
