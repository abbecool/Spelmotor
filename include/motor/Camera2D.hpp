#pragma once

#include <motor/RenderTypes.hpp>
#include <motor/Vec2.hpp>

#include <optional>

namespace motor
{
class Camera2D
{
public:
    void setPosition(Vec2 topLeft) { m_base = topLeft; }
    void move(Vec2 delta) { m_base += delta; }
    Vec2 position() const { return m_pan ? m_pan->current : m_base + m_offset; }

    // Positive zoom steps reduce the window scale around the virtual center.
    void setZoom(int steps) { m_zoom = steps; }
    int zoom() const { return m_zoom; }
    RenderView view(int windowScale, Vec2 virtualSize) const
    {
        const Vec2 origin = virtualSize * (0.5f * m_zoom);
        const Vec2 pos = position();
        return {pos.x, pos.y, static_cast<float>(windowScale - m_zoom),
                origin.x, origin.y};
    }

    // Travel to target, hold, then return. The pan overrides shake and
    // releases the view to the latest base position on completion.
    void startPan(Vec2 target, float unitsPerSecond, int holdMs);
    bool panning() const { return m_pan.has_value(); }
    void startShake(float magnitude, int durationMs);
    // One fixed simulation step (60 Hz movement, 16 ms effect timers).
    void tick();

private:
    struct Pan
    {
        Vec2 start;
        Vec2 target;
        Vec2 current;
        double distance;
        double step;
        int holdMs;
        double traveled = 0;
    };
    std::optional<Pan> m_pan;
    Vec2 m_base;
    Vec2 m_offset;
    float m_magnitude = 0;
    int m_shakeMs = 0;
    int m_zoom = 0;
};
}
