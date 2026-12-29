#pragma once

#include <motor/Camera3D.hpp>
#include <motor/Window.hpp>

#include <algorithm>
#include <unordered_set>

namespace example3d
{
// Game-owned free flight and mouse-look behavior for the minimal 3D template.
class SpectatorControls
{
public:
    bool handle(const motor::InputEvent& event)
    {
        using Type = motor::InputEvent::Type;
        if (event.type == Type::FocusLost)
        {
            held_.clear();
            const bool wasCaptured = captured_;
            captured_ = false;
            return wasCaptured;
        }
        if (event.type == Type::Press)
        {
            if (event.code == motor::InputCode::MouseLeft)
            {
                const bool changed = !captured_;
                captured_ = true;
                return changed;
            }
            if (event.code == motor::InputCode::Escape)
            {
                held_.clear();
                const bool wasCaptured = captured_;
                captured_ = false;
                return wasCaptured;
            }
            held_.insert(event.code);
        }
        else if (event.type == Type::Release)
        {
            held_.erase(event.code);
        }
        else if (event.type == Type::RelativePointerMove && captured_)
        {
            constexpr float sensitivity = 0.12f;
            yawDegrees_ -= event.x * sensitivity;
            pitchDegrees_ = std::clamp(pitchDegrees_ - event.y * sensitivity,
                                       -89.0f, 89.0f);
        }
        return false;
    }

    void update(float deltaSeconds)
    {
        motor::Vec3 horizontal{};
        if (held(motor::InputCode::W)) horizontal.z -= 1.0f;
        if (held(motor::InputCode::S)) horizontal.z += 1.0f;
        if (held(motor::InputCode::A)) horizontal.x -= 1.0f;
        if (held(motor::InputCode::D)) horizontal.x += 1.0f;

        const auto yaw = yawRotation();
        const auto pitchedForward = orientation().rotate({0, 0, -1});
        const auto strafe = yaw.rotate({1, 0, 0});
        motor::Vec3 movement = pitchedForward * -horizontal.z + strafe * horizontal.x;
        if (held(motor::InputCode::Space)) movement.y += 1.0f;
        if (held(motor::InputCode::LeftShift) || held(motor::InputCode::RightShift))
            movement.y -= 1.0f;

        constexpr float speed = 5.0f;
        position_ += movement.norm() * (speed * deltaSeconds);
    }

    motor::Camera3D camera() const
    {
        motor::Camera3D result;
        result.setPosition(position_);
        result.setOrientation(orientation());
        return result;
    }

    const motor::Vec3& position() const { return position_; }
    float pitchDegrees() const { return pitchDegrees_; }
    bool captured() const { return captured_; }

private:
    bool held(motor::InputCode code) const { return held_.contains(code); }
    motor::Quaternion yawRotation() const
    {
        return motor::Quaternion::fromAxisAngleDegrees({0, 1, 0}, yawDegrees_);
    }
    motor::Quaternion orientation() const
    {
        return yawRotation() *
               motor::Quaternion::fromAxisAngleDegrees({1, 0, 0}, pitchDegrees_);
    }

    motor::Vec3 position_{0.0f, 1.5f, 1.0f};
    float yawDegrees_ = 0.0f;
    float pitchDegrees_ = 0.0f;
    bool captured_ = false;
    std::unordered_set<motor::InputCode> held_;
};
} // namespace example3d
