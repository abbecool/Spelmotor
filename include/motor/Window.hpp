#pragma once

#include <motor/InputCode.hpp>
#include <memory>
#include <optional>
#include <string>

struct SDL_Window;

namespace motor
{
struct DisplaySize
{
    int w, h;
};

struct InputEvent
{
    enum class Type
    {
        Press,
        Release,
        PointerMove,
        Wheel,
        Quit,
        RelativePointerMove,
        FocusLost
    };
    Type type;
    InputCode code{};
    // PointerMove uses window-local coordinates; RelativePointerMove uses deltas.
    float x = 0, y = 0;
    int scroll = 0;
};

class Window
{
    friend class Engine;
    struct VideoSession
    {
        VideoSession();
        ~VideoSession();
    };
    VideoSession m_video;
    std::unique_ptr<SDL_Window, void (*)(SDL_Window*)> m_handle;
    bool m_mouseCaptured = false;

public:
    enum class Graphics { Default, OpenGL };
    Window(const char* title, int width, int height,
           Graphics graphics = Graphics::Default);
    ~Window();
    Window(const Window&) = delete;
    Window& operator=(const Window&) = delete;

    DisplaySize currentDisplaySize(int fallbackWidth, int fallbackHeight) const;
    DisplaySize pixelSize() const;
    void setWindowSize(int width, int height);
    void setWindowTitle(const char* title);
    void setWindowTitle(const std::string& title);
    void setFullscreen(bool enabled);
    bool isFullscreen() const;
    void setMouseCapture(bool captured);
    bool isMouseCaptured() const;
    std::optional<InputEvent> pollEvent();
    void setIcon(const char* path);
    void setPosition(int x, int y);
};
} // namespace motor
