#include <motor/Window.hpp>

#include <SDL3/SDL.h>
#include <SDL3_image/SDL_image.h>
#include <stdexcept>
#include <string>

namespace motor
{
namespace
{
std::optional<InputCode> inputCodeFromKey(SDL_Keycode key)
{
    switch (key)
    {
    case SDLK_W: return InputCode::W;
    case SDLK_UP: return InputCode::Up;
    case SDLK_S: return InputCode::S;
    case SDLK_DOWN: return InputCode::Down;
    case SDLK_A: return InputCode::A;
    case SDLK_LEFT: return InputCode::Left;
    case SDLK_D: return InputCode::D;
    case SDLK_RIGHT: return InputCode::Right;
    case SDLK_I: return InputCode::I;
    case SDLK_L: return InputCode::L;
    case SDLK_E: return InputCode::E;
    case SDLK_SPACE: return InputCode::Space;
    case SDLK_LSHIFT: return InputCode::LeftShift;
    case SDLK_RSHIFT: return InputCode::RightShift;
    case SDLK_LCTRL: return InputCode::LeftCtrl;
    case SDLK_ESCAPE: return InputCode::Escape;
    case SDLK_U: return InputCode::U;
    case SDLK_J: return InputCode::J;
    case SDLK_R: return InputCode::R;
    case SDLK_T: return InputCode::T;
    case SDLK_X: return InputCode::X;
    case SDLK_Z: return InputCode::Z;
    case SDLK_PLUS: return InputCode::Plus;
    case SDLK_MINUS: return InputCode::Minus;
    case SDLK_Q: return InputCode::Q;
    case SDLK_P: return InputCode::P;
    case SDLK_O: return InputCode::O;
    case SDLK_K: return InputCode::K;
    case SDLK_C: return InputCode::C;
    case SDLK_F: return InputCode::F;
    case SDLK_V: return InputCode::V;
    case SDLK_F3: return InputCode::F3;
    case SDLK_F4: return InputCode::F4;
    case SDLK_F5: return InputCode::F5;
    case SDLK_1: return InputCode::Num1;
    case SDLK_2: return InputCode::Num2;
    case SDLK_3: return InputCode::Num3;
    case SDLK_7: return InputCode::Num7;
    case SDLK_8: return InputCode::Num8;
    case SDLK_9: return InputCode::Num9;
    case SDLK_DELETE: return InputCode::Delete;
    default: return std::nullopt;
    }
}
} // namespace

Window::VideoSession::VideoSession()
{
    if (!SDL_InitSubSystem(SDL_INIT_VIDEO))
    {
        throw std::runtime_error(std::string("SDL_Init failed: ") + SDL_GetError());
    }
}

Window::VideoSession::~VideoSession()
{
    SDL_QuitSubSystem(SDL_INIT_VIDEO);
}

Window::Window(const char* title, int width, int height, Graphics graphics)
    : m_handle(nullptr, SDL_DestroyWindow)
{
    SDL_WindowFlags flags = SDL_WINDOW_RESIZABLE;
    if (graphics == Graphics::OpenGL)
    {
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
        flags |= SDL_WINDOW_OPENGL;
    }
    m_handle.reset(SDL_CreateWindow(title, width, height, flags));
    if (!m_handle)
    {
        throw std::runtime_error(std::string("Window creation failed: ") + SDL_GetError());
    }
}

Window::~Window() = default;

DisplaySize Window::currentDisplaySize(int fallbackWidth, int fallbackHeight) const
{
    if (const auto* mode = SDL_GetCurrentDisplayMode(SDL_GetPrimaryDisplay()))
    {
        return {mode->w, mode->h};
    }
    return {fallbackWidth, fallbackHeight};
}

DisplaySize Window::pixelSize() const
{
    int width = 0;
    int height = 0;
    SDL_GetWindowSizeInPixels(m_handle.get(), &width, &height);
    return {width, height};
}

void Window::setIcon(const char* path)
{
    if (SDL_Surface* icon = IMG_Load(path))
    {
        SDL_SetWindowIcon(m_handle.get(), icon);
        SDL_DestroySurface(icon);
    }
}

void Window::setPosition(int x, int y)
{
    SDL_SetWindowPosition(m_handle.get(), x, y);
}

void Window::setWindowSize(int width, int height)
{
    SDL_SetWindowSize(m_handle.get(), width, height);
}

void Window::setWindowTitle(const char* title)
{
    SDL_SetWindowTitle(m_handle.get(), title);
}

void Window::setWindowTitle(const std::string& title)
{
    setWindowTitle(title.c_str());
}

void Window::setFullscreen(bool enabled)
{
    SDL_SetWindowFullscreen(m_handle.get(), enabled);
}

bool Window::isFullscreen() const
{
    return (SDL_GetWindowFlags(m_handle.get()) & SDL_WINDOW_FULLSCREEN) != 0;
}

void Window::setMouseCapture(bool captured)
{
    if (captured == m_mouseCaptured)
    {
        return;
    }
    if (!SDL_SetWindowRelativeMouseMode(m_handle.get(), captured))
    {
        throw std::runtime_error(std::string("Mouse capture change failed: ") + SDL_GetError());
    }
    m_mouseCaptured = captured;
    // Relative motion accumulated before the mode transition must not affect
    // the first turn after capture or after returning to pointer interaction.
    SDL_FlushEvent(SDL_EVENT_MOUSE_MOTION);
}

bool Window::isMouseCaptured() const
{
    return m_mouseCaptured;
}

std::optional<InputEvent> Window::pollEvent()
{
    using Type = InputEvent::Type;
    SDL_Event event;
    while (SDL_PollEvent(&event))
    {
        switch (event.type)
        {
        case SDL_EVENT_QUIT:
            return InputEvent{Type::Quit};
        case SDL_EVENT_WINDOW_FOCUS_LOST:
            setMouseCapture(false);
            return InputEvent{Type::FocusLost};
        case SDL_EVENT_KEY_DOWN:
        case SDL_EVENT_KEY_UP:
            if (auto code = inputCodeFromKey(event.key.key))
            {
                return InputEvent{event.key.down ? Type::Press : Type::Release, *code};
            }
            break;
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP:
            if (event.button.button == SDL_BUTTON_LEFT || event.button.button == SDL_BUTTON_RIGHT)
            {
                auto code = event.button.button == SDL_BUTTON_LEFT
                                ? InputCode::MouseLeft : InputCode::MouseRight;
                return InputEvent{event.button.down ? Type::Press : Type::Release,
                                  code, event.button.x, event.button.y};
            }
            break;
        case SDL_EVENT_MOUSE_MOTION:
            return m_mouseCaptured
                       ? InputEvent{Type::RelativePointerMove, {}, event.motion.xrel,
                                    event.motion.yrel}
                       : InputEvent{Type::PointerMove, {}, event.motion.x, event.motion.y};
        case SDL_EVENT_MOUSE_WHEEL:
            return InputEvent{Type::Wheel, InputCode::MouseWheel, event.wheel.x,
                              event.wheel.y, event.wheel.integer_y};
        }
    }
    return std::nullopt;
}
} // namespace motor
