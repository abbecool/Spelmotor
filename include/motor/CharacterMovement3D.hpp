#pragma once

#include <motor/CharacterPhysics3D.hpp>
#include <motor/Vec2.hpp>

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace motor
{

// Horizontal input is in view space: x is right and y is forward. The system
// reads yaw only, so looking up or down never changes the walking direction.
struct CCharacterMovement3D
{
    Vec2 input{};
    float walkingSpeed = 1.5f;
    float runningSpeed = 4.0f;
    bool running = false;
};

// Move grounded characters across the rendered Heightfield triangles. The
// Heightfield is the shared source for ground contact, including chunk seams.
template<typename Offset>
void updateHeightfieldCharacterMovement(ECS<Offset>& world,
                                        const Heightfield& heightfield,
                                        float deltaSeconds,
                                        float viewYawRadians,
                                        Vec3 placement = {})
{
    detail::validateHeightfield(heightfield);
    if (!std::isfinite(deltaSeconds) || deltaSeconds < 0.0f ||
        !std::isfinite(viewYawRadians) || !std::isfinite(placement.x) ||
        !std::isfinite(placement.y) || !std::isfinite(placement.z))
    {
        throw std::invalid_argument(
            "Character movement interval must be finite and non-negative; yaw and placement must be finite");
    }

    const float minX = placement.x;
    const float minZ = placement.z;
    const float maxX = minX + static_cast<float>(heightfield.columns - 1) *
                                   heightfield.spacing;
    const float maxZ = minZ + static_cast<float>(heightfield.rows - 1) *
                                   heightfield.spacing;
    if (!std::isfinite(maxX) || !std::isfinite(maxZ))
        throw std::invalid_argument("Character movement Heightfield bounds must be finite");
    const float cosine = std::cos(viewYawRadians);
    const float sine = std::sin(viewYawRadians);

    for (auto [entity, transform, movement, gravity] :
         world.template View<CTransform3D, CCharacterMovement3D,
                             CCharacterGravity3D>())
    {
        (void)entity;
        if (!std::isfinite(movement.input.x) || !std::isfinite(movement.input.y) ||
            !std::isfinite(movement.walkingSpeed) || movement.walkingSpeed < 0.0f ||
            !std::isfinite(movement.runningSpeed) || movement.runningSpeed < 0.0f ||
            !std::isfinite(gravity.footOffset) || gravity.footOffset < 0.0f)
        {
            throw std::invalid_argument(
                "Character movement input must be finite; speeds and foot offset must be finite and non-negative");
        }
        if (!gravity.grounded || deltaSeconds == 0.0f)
            continue;

        const float inputLength = std::hypot(movement.input.x, movement.input.y);
        if (inputLength > 0.0f)
        {
            const float scale = (movement.running ? movement.runningSpeed
                                                  : movement.walkingSpeed) *
                                deltaSeconds / std::max(1.0f, inputLength);
            const float right = movement.input.x * scale;
            const float forward = movement.input.y * scale;
            // At yaw zero, view-forward is -Z and view-right is +X.
            transform.position.x += right * cosine + forward * sine;
            transform.position.z += right * sine - forward * cosine;
        }

        transform.position.x = std::clamp(transform.position.x, minX, maxX);
        transform.position.z = std::clamp(transform.position.z, minZ, maxZ);
        if (const auto ground = heightfieldGroundHeight(
                heightfield, transform.position.x, transform.position.z, placement))
        {
            transform.position.y = *ground + gravity.footOffset;
            gravity.verticalVelocity = 0.0f;
            gravity.grounded = true;
        }
        else
        {
            gravity.grounded = false;
        }
    }
}

} // namespace motor
