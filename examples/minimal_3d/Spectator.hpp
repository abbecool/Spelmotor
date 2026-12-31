#pragma once

#include <motor/Camera3D.hpp>
#include <motor/Components3D.hpp>
#include <motor/ECS.hpp>
#include <motor/Vec2.hpp>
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
            return release();
        if (event.type == Type::Press)
        {
            if (event.code == motor::InputCode::MouseLeft)
            {
                const bool changed = !captured_;
                captured_ = true;
                return changed;
            }
            if (event.code == motor::InputCode::Escape)
                return release();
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

    void update(float deltaSeconds, float speed = 5.0f, bool fast = false)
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

        position_ += movement.norm() * ((fast ? speed * 5.0f : speed) * deltaSeconds);
    }

    motor::Camera3D camera() const
    {
        motor::Camera3D result;
        result.setPosition(position_);
        result.setOrientation(orientation());
        return result;
    }

    const motor::Vec3& position() const { return position_; }
    void setPosition(motor::Vec3 position) { position_ = position; }
    float pitchDegrees() const { return pitchDegrees_; }
    bool captured() const { return captured_; }
    bool fast() const { return held(motor::InputCode::LeftCtrl); }
    float yawRadians() const
    {
        constexpr float degreesToRadians = 0.01745329251994329577f;
        return -yawDegrees_ * degreesToRadians;
    }
    motor::Vec2 walkingInput() const
    {
        return {static_cast<float>(held(motor::InputCode::D)) -
                    static_cast<float>(held(motor::InputCode::A)),
                static_cast<float>(held(motor::InputCode::W)) -
                    static_cast<float>(held(motor::InputCode::S))};
    }

private:
    bool release()
    {
        held_.clear();
        const bool wasCaptured = captured_;
        captured_ = false;
        return wasCaptured;
    }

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

inline void populateWorld(motor::ECS<>& world, motor::MeshHandle box,
                          motor::MeshHandle plane)
{
    const auto addMesh = [&world](motor::MeshHandle mesh, motor::Vec3 position,
                                  motor::Vec3 scale) {
        const auto entity = world.addEntity();
        motor::CTransform3D transform;
        transform.position = position;
        transform.scale = scale;
        world.addComponent<motor::CTransform3D>(entity, transform);
        world.addComponent<motor::CMesh>(entity, mesh);
    };

    addMesh(plane, {0.0f, 0.0f, 0.0f}, {60.0f, 1.0f, 60.0f});
    addMesh(box, {-4.0f, 0.6f, -5.0f}, {1.2f, 1.2f, 1.2f});
    addMesh(box, {-1.0f, 1.0f, -7.0f}, {1.8f, 2.0f, 1.4f});
    addMesh(box, {2.3f, 0.7f, -4.5f}, {1.4f, 1.4f, 1.4f});
    addMesh(box, {5.0f, 1.2f, -9.0f}, {2.2f, 2.4f, 1.4f});
    addMesh(box, {-6.0f, 2.2f, -12.0f}, {2.0f, 0.8f, 4.0f});
    addMesh(box, {0.0f, 3.2f, -14.0f}, {4.0f, 0.7f, 2.0f});
    addMesh(box, {6.0f, 2.8f, -16.0f}, {3.0f, 0.7f, 3.0f});
    addMesh(box, {-3.5f, 1.0f, -20.0f}, {2.0f, 2.0f, 2.0f});
    addMesh(box, {3.8f, 1.4f, -23.0f}, {1.3f, 2.8f, 1.3f});
    addMesh(box, {0.0f, 0.6f, -28.0f}, {1.2f, 1.2f, 1.2f});
}
} // namespace example3d
