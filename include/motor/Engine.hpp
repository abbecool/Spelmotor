#pragma once

#include <motor/Audio.hpp>
#include <motor/RenderBackend.hpp>
#include <motor/RenderDriver.hpp>
#include <motor/render3d/Renderer3D.hpp>
#include <motor/Window.hpp>

#include <chrono>
#include <functional>
#include <memory>
#include <string>

namespace motor
{
struct EngineConfig
{
    std::string title = "motor";
    int width = 800;
    int height = 600;
    RenderDriver driver = RenderDriver::SDLRenderer;
    int framerate = 60; // Zero disables the cap.
};

class Engine
{
    using Clock = std::chrono::steady_clock;

    // The window must outlive the renderer and its graphics context.
    Window m_window;
    Clock::time_point m_frameStart = Clock::now();
    Clock::time_point m_lastFrameStart = m_frameStart;
    Clock::time_point m_lastFpsUpdate = m_frameStart;
    Audio m_audio;
    std::unique_ptr<RenderBackend> m_renderer;
    std::unique_ptr<Renderer3D> m_renderer3D;
    bool m_openGLDriver = false;
    bool m_hasBegunFrame = false;
    int m_framerate;
    std::chrono::nanoseconds m_elapsed{};
    float m_deltaSeconds = 0.0f;
    int m_samples = 0;
    int m_fps = 0;

public:
    explicit Engine(const EngineConfig& config = {});

    Window& window() { return m_window; }
    RenderBackend& renderer() { return *m_renderer; }
    Renderer3D& renderer3D();
    Audio& audio() { return m_audio; }
    int framerate() const { return m_framerate; }
    float deltaSeconds() const { return m_deltaSeconds; }

    void beginFrame(Color clear = {0, 0, 0, 255});
    // Optionally draw the uncapped FPS after sampling, before waiting and presenting.
    void endFrame(const std::function<void(int)>& drawFps = {});
};
} // namespace motor
