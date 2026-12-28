#include <motor/Camera2D.hpp>

#include <cmath>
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
        const double distance = std::hypot(double(target.x) - m_base.x,
                                           double(target.y) - m_base.y);
        m_pan = Pan{m_base, target, m_base, distance, unitsPerSecond / 60.0, holdMs};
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
    if (!returning && pan.traveled >= pan.distance)
    {
        pan.holdMs -= 16;
        if (pan.holdMs <= 0)
        {
            pan.traveled = 0;
        }
        return;
    }
    // A single step can be smaller than the spacing between float positions.
    pan.traveled += pan.step;
    if (pan.traveled < pan.distance)
    {
        const Vec2 from = returning ? pan.target : pan.start;
        const Vec2 to = returning ? pan.start : pan.target;
        const double t = pan.traveled / pan.distance;
        pan.current = {static_cast<float>(std::lerp(double(from.x), double(to.x), t)),
                       static_cast<float>(std::lerp(double(from.y), double(to.y), t))};
    }
    else if (returning)
    {
        m_pan.reset();
    }
    else
    {
        pan.current = pan.target;
    }
}
}
