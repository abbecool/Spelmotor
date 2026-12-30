#include <motor/Window.hpp>

#include <SDL3/SDL.h>
#include "test_require.hpp"

#include <iostream>
#include <stdexcept>

namespace
{
void pushMouseMotion(float x, float y, float xrel, float yrel)
{
    SDL_Event event{};
    event.type = SDL_EVENT_MOUSE_MOTION;
    event.motion.x = x;
    event.motion.y = y;
    event.motion.xrel = xrel;
    event.motion.yrel = yrel;
    test::require(SDL_PushEvent(&event), "could not push mouse motion");
}

void pushKey(SDL_Keycode key)
{
    SDL_Event event{};
    event.type = SDL_EVENT_KEY_DOWN;
    event.key.key = key;
    event.key.down = true;
    test::require(SDL_PushEvent(&event), "could not push key press");
}

motor::InputEvent pollUntil(motor::Window& window, motor::InputEvent::Type type)
{
    for (int attempt = 0; attempt < 32; ++attempt)
    {
        const auto event = window.pollEvent();
        if (event && event->type == type)
            return *event;
    }
    throw std::runtime_error("expected input event was not delivered");
}

void applySpectatorCapturePolicy(motor::Window& window,
                                 const motor::InputEvent& event, float& yaw)
{
    if (event.type == motor::InputEvent::Type::Press &&
        event.code == motor::InputCode::MouseLeft && !window.isMouseCaptured())
        window.setMouseCapture(true);
    else if (event.type == motor::InputEvent::Type::Press &&
             event.code == motor::InputCode::Escape && window.isMouseCaptured())
        window.setMouseCapture(false);
    else if (event.type == motor::InputEvent::Type::RelativePointerMove)
        yaw += event.x;
}

void testMouseCaptureAndRelativeMotion()
{
    motor::Window window("input test", 320, 240);
    SDL_Event click{};
    click.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
    click.button.button = SDL_BUTTON_LEFT;
    click.button.down = true;
    test::require(SDL_PushEvent(&click), "could not push capture click");
    float yaw = 0;
    applySpectatorCapturePolicy(
        window, pollUntil(window, motor::InputEvent::Type::Press), yaw);
    test::require(window.isMouseCaptured(), "window did not capture the mouse");

    const float deltas[][2] = {{4, -3}, {-2, 5}, {7, 1}};
    for (const auto& delta : deltas)
    {
        pushMouseMotion(120, 80, delta[0], delta[1]);
        const auto relative = pollUntil(
            window, motor::InputEvent::Type::RelativePointerMove);
        test::require(relative.x == delta[0] && relative.y == delta[1],
                "continuous captured motion must preserve each relative delta");
        applySpectatorCapturePolicy(window, relative, yaw);
    }
    test::require(yaw == 9, "repeated relative deltas must accumulate Game yaw");

    pushKey(SDLK_ESCAPE);
    const auto escape = pollUntil(window, motor::InputEvent::Type::Press);
    test::require(escape.code == motor::InputCode::Escape,
            "Escape must reach the Game through Window input");
    applySpectatorCapturePolicy(window, escape, yaw);
    test::require(!window.isMouseCaptured(), "window did not release the mouse");
    pushMouseMotion(120, 80, 4, -3);
    bool sawAbsolute = false;
    for (int attempt = 0; attempt < 8; ++attempt)
    {
        const auto absolute = window.pollEvent();
        if (absolute && absolute->type == motor::InputEvent::Type::PointerMove &&
            absolute->x == 120 && absolute->y == 80)
        {
            sawAbsolute = true;
            break;
        }
    }
    test::require(sawAbsolute,
            "uncaptured motion must preserve absolute pointer coordinates");
}

void testFocusLossReleasesCapture()
{
    motor::Window window("focus test", 320, 240);
    window.setMouseCapture(true);

    SDL_Event event{};
    event.type = SDL_EVENT_WINDOW_FOCUS_LOST;
    test::require(SDL_PushEvent(&event), "could not push focus loss");
    const auto focusLost = window.pollEvent();
    test::require(focusLost && focusLost->type == motor::InputEvent::Type::FocusLost,
            "focus loss must be observable");
    test::require(!window.isMouseCaptured(), "focus loss must release capture");

    window.setMouseCapture(true);
    pushMouseMotion(0, 0, 2, 1);
    bool sawFreshRelative = false;
    for (int attempt = 0; attempt < 8; ++attempt)
    {
        const auto recaptured = window.pollEvent();
        if (recaptured &&
            recaptured->type == motor::InputEvent::Type::RelativePointerMove &&
            recaptured->x == 2 && recaptured->y == 1)
        {
            sawFreshRelative = true;
            break;
        }
    }
    test::require(sawFreshRelative,
            "recapture must deliver fresh relative motion");
}

void testPixelSizeIsAvailable()
{
    motor::Window window("pixel size test", 320, 240);
    const auto size = window.pixelSize();
    test::require(size.w > 0 && size.h > 0,
                  "window pixel size must report positive drawable dimensions");
}
} // namespace

int main()
{
    try
    {
        testMouseCaptureAndRelativeMotion();
        testFocusLossReleasesCapture();
        testPixelSizeIsAvailable();
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return 0;
}
