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

void pushMouseMotion(float x, float y, float xrel, float yrel)
{
    SDL_Event event{};
    event.type = SDL_EVENT_MOUSE_MOTION;
    event.motion.x = x;
    event.motion.y = y;
    event.motion.xrel = xrel;
    event.motion.yrel = yrel;
    require(SDL_PushEvent(&event), "could not push mouse motion");
}

void testMouseCaptureAndRelativeMotion()
{
    motor::Window window("input test", 320, 240);
    pushMouseMotion(20, 20, 90, 90);
    window.setMouseCapture(true);
    require(window.isMouseCaptured(), "window did not capture the mouse");

    pushMouseMotion(120, 80, 4, -3);
    bool sawFreshRelative = false;
    for (int attempt = 0; attempt < 8; ++attempt)
    {
        const auto relative = window.pollEvent();
        if (relative && relative->type == motor::InputEvent::Type::RelativePointerMove &&
            relative->x == 4 && relative->y == -3)
        {
            sawFreshRelative = true;
            break;
        }
    }
    require(sawFreshRelative,
            "captured motion must expose relative deltas");

    window.setMouseCapture(false);
    require(!window.isMouseCaptured(), "window did not release the mouse");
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
    require(sawAbsolute,
            "uncaptured motion must preserve absolute pointer coordinates");
}

void testFocusLossReleasesCapture()
{
    motor::Window window("focus test", 320, 240);
    window.setMouseCapture(true);

    SDL_Event event{};
    event.type = SDL_EVENT_WINDOW_FOCUS_LOST;
    require(SDL_PushEvent(&event), "could not push focus loss");
    const auto focusLost = window.pollEvent();
    require(focusLost && focusLost->type == motor::InputEvent::Type::FocusLost,
            "focus loss must be observable");
    require(!window.isMouseCaptured(), "focus loss must release capture");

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
    require(sawFreshRelative,
            "recapture must deliver fresh relative motion");
}
} // namespace

int main()
{
    try
    {
        testMouseCaptureAndRelativeMotion();
        testFocusLossReleasesCapture();
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return 0;
}
