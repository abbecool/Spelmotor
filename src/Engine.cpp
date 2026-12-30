#include <motor/Engine.hpp>
#include "OpenGLRenderBackend.hpp"
#include "SDLRenderBackend.hpp"
#include "render3d/OpenGLRenderer3D.hpp"

#include <SDL3/SDL.h>

#include <stdexcept>
#include <thread>

namespace motor
{
Engine::Engine(const EngineConfig& config)
    : m_window(config.title.c_str(), config.width, config.height,
               config.driver == RenderDriver::OpenGL ? Window::Graphics::OpenGL
                                                     : Window::Graphics::Default),
      m_framerate(config.framerate)
{
    auto* handle = m_window.m_handle.get();
    switch (config.driver)
    {
    case RenderDriver::SDLRenderer:
        m_renderer = std::make_unique<SDLRenderBackend>(handle);
        break;
    case RenderDriver::OpenGL:
    {
        auto backend = std::make_unique<OpenGLRenderBackend>(handle);
        m_openGLDriver = true;
        m_renderer = std::move(backend);
        break;
    }
    default:
        throw std::invalid_argument("Unknown render driver.");
    }
}

Renderer3D& Engine::renderer3D()
{
    if (!m_openGLDriver)
    {
        throw std::runtime_error(
            "3D rendering is unavailable with the SDL renderer; select the OpenGL driver.");
    }
    if (!m_renderer3D)
    {
        int depthBits = 0;
        if (!SDL_GL_GetAttribute(SDL_GL_DEPTH_SIZE, &depthBits) || depthBits <= 0)
            throw std::runtime_error("OpenGL 3D rendering requires a depth buffer.");
        m_renderer3D = std::make_unique<OpenGLRenderer3D>(
            static_cast<OpenGLRenderBackend*>(m_renderer.get()));
    }
    return *m_renderer3D;
}

void Engine::beginFrame(Color clear)
{
    const auto frameStart = Clock::now();
    m_deltaSeconds = m_hasBegunFrame
                         ? std::chrono::duration<float>(frameStart - m_lastFrameStart).count()
                         : 0.0f;
    m_lastFrameStart = frameStart;
    m_hasBegunFrame = true;
    if (m_renderer3D)
        static_cast<OpenGLRenderer3D*>(m_renderer3D.get())->beginFrame();
    m_renderer->beginFrame(clear);
}

void Engine::endFrame(const std::function<void(int)>& drawFps)
{
    using namespace std::chrono;
    const auto now = Clock::now();
    const auto duration = now - m_frameStart;
    if (drawFps)
    {
        m_elapsed += duration_cast<nanoseconds>(duration);
        ++m_samples;
        if (now - m_lastFpsUpdate >= seconds(1))
        {
            const auto average = m_elapsed / m_samples;
            m_fps = average.count() > 0 ? seconds(1) / average : 0;
            m_elapsed = {};
            m_samples = 0;
            m_lastFpsUpdate = now;
        }
        drawFps(m_fps);
    }

    if (m_framerate > 0)
    {
        const auto target = milliseconds(1000 / m_framerate);
        if (duration < target)
        {
            std::this_thread::sleep_for(target - duration);
        }
    }
    // Presentation time belongs to the next frame.
    m_frameStart = Clock::now();
    m_renderer->endFrame();
}
} // namespace motor
