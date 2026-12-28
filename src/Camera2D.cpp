#include <motor/Camera2D.hpp>

#include <cstdlib>

namespace motor
{
void Camera2D::startShake(float magnitude, int durationMs)
{
    m_offset = {};
    m_magnitude = magnitude;
    m_shakeMs = durationMs;
}

void Camera2D::startPan(Vec2 target, float unitsPerSecond, int holdMs)
{
    m_pan.reset();
    if (unitsPerSecond > 0 && holdMs > 0)
    {
        m_pan = Pan{m_base, target, m_base, unitsPerSecond / 60.0f, holdMs};
    }
}

void Camera2D::tick()
{
    m_offset = {};
    if (m_shakeMs > 0)
    {
        m_shakeMs -= 16;
        if (m_shakeMs > 0)
        {
            const auto sample = [this] {
                return ((std::rand() % 2001) / 1000.0f - 1.0f) * m_magnitude;
            };
            m_offset = {sample(), sample()};
            m_magnitude *= 0.9f;
        }
    }

    if (!m_pan)
    {
        return;
    }
    auto& pan = *m_pan;
    const bool returning = pan.holdMs <= 0;
    if (!returning && pan.current == pan.target)
    {
        pan.holdMs -= 16;
        return;
    }
    const Vec2 destination = returning ? pan.start : pan.target;
    const Vec2 delta = destination - pan.current;
    if (delta.length() > pan.step)
    {
        pan.current += delta.norm(pan.step);
    }
    else if (returning)
    {
        m_pan.reset();
    }
    else
    {
        pan.current = destination;
    }
}
}
