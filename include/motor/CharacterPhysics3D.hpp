#pragma once

#include <motor/Components3D.hpp>
#include <motor/ECS.hpp>
#include <motor/render3d/Geometry3D.hpp>

#include <cmath>
#include <stdexcept>

namespace motor
{

// Vertical state for a character whose transform origin may be above its feet.
struct CCharacterGravity3D
{
    float verticalVelocity = 0.0f;
    float footOffset = 0.0f;
    bool grounded = false;
};

// Integrates gravity and resolves the character's feet against the rendered
// Heightfield triangles. Characters outside the field continue falling freely.
template<typename Offset>
void updateHeightfieldGravity(ECS<Offset>& world,
                              const Heightfield& heightfield,
                              float deltaSeconds,
                              Vec3 placement = {},
                              float gravityAcceleration = 9.81f)
{
    if (!std::isfinite(deltaSeconds) || deltaSeconds < 0.0f ||
        !std::isfinite(gravityAcceleration) || gravityAcceleration < 0.0f)
    {
        throw std::invalid_argument(
            "Gravity update interval and acceleration must be finite and non-negative");
    }

    detail::validateHeightfieldShape(heightfield);
    for (auto [entity, transform, gravity] :
         world.template View<CTransform3D, CCharacterGravity3D>())
    {
        (void)entity;
        if (!std::isfinite(gravity.footOffset) || gravity.footOffset < 0.0f ||
            !std::isfinite(gravity.verticalVelocity))
        {
            throw std::invalid_argument(
                "Character foot offset and vertical velocity must be finite");
        }

        const auto ground = heightfieldGroundHeight(
            heightfield, transform.position.x, transform.position.z, placement);
        const float feet = transform.position.y - gravity.footOffset;
        const float contactTolerance = 8.0f * std::numeric_limits<float>::epsilon() *
            std::max({1.0f, std::abs(feet), std::abs(ground.value_or(0.0f)),
                      std::abs(gravity.footOffset)});
        if (ground && feet <= *ground + contactTolerance)
        {
            transform.position.y = *ground + gravity.footOffset;
            gravity.verticalVelocity = 0.0f;
            gravity.grounded = true;
            continue;
        }

        gravity.grounded = false;
        gravity.verticalVelocity -= gravityAcceleration * deltaSeconds;
        transform.position.y += gravity.verticalVelocity * deltaSeconds;

        const auto updatedGround = heightfieldGroundHeight(
            heightfield, transform.position.x, transform.position.z, placement);
        if (updatedGround &&
            transform.position.y - gravity.footOffset <= *updatedGround + contactTolerance)
        {
            transform.position.y = *updatedGround + gravity.footOffset;
            gravity.verticalVelocity = 0.0f;
            gravity.grounded = true;
        }
    }
}

} // namespace motor
