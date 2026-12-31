#pragma once

#include <motor/CharacterPhysics3D.hpp>
#include <motor/Vec2.hpp>

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>
#include <vector>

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
    // Maximum uphill inclination in radians; 45 degrees is the default.
    float maxUphillAngleRadians = 0.7853981633974483f;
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
    detail::validateHeightfieldShape(heightfield);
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
            !std::isfinite(movement.maxUphillAngleRadians) ||
            movement.maxUphillAngleRadians < 0.0f ||
            movement.maxUphillAngleRadians > 1.5707963267948966f ||
            !std::isfinite(gravity.footOffset) || gravity.footOffset < 0.0f)
        {
            throw std::invalid_argument(
                "Character movement input must be finite; speeds and foot offset must be finite and non-negative, and uphill angle must be in [0, pi/2]");
        }
        if (!gravity.grounded || deltaSeconds == 0.0f)
            continue;

        const float inputLength = std::hypot(movement.input.x, movement.input.y);
        const float startX = transform.position.x;
        const float startZ = transform.position.z;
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
        const float travelX = transform.position.x - startX;
        const float travelZ = transform.position.z - startZ;
        const float travelLength = std::hypot(travelX, travelZ);
        if (travelLength > 0.0f && movement.maxUphillAngleRadians < 1.5707963267948966f)
        {
            // Split the travel segment at every Heightfield cell and rendered
            // triangle boundary so a long or diagonal step cannot skip a steep
            // uphill face. Each interval then has one constant face normal.
            std::vector<double> boundaries{0.0, 1.0};
            const auto addBoundary = [&](double amount) {
                if (amount > 0.0 && amount < 1.0)
                    boundaries.push_back(amount);
            };
            if (travelX != 0.0f)
            {
                for (std::size_t column = 1; column + 1 < heightfield.columns; ++column)
                {
                    const double x = static_cast<double>(placement.x +
                        static_cast<float>(column) * heightfield.spacing);
                    addBoundary((x - startX) / travelX);
                }
            }
            if (travelZ != 0.0f)
            {
                for (std::size_t row = 1; row + 1 < heightfield.rows; ++row)
                {
                    const double z = static_cast<double>(placement.z +
                        static_cast<float>(row) * heightfield.spacing);
                    addBoundary((z - startZ) / travelZ);
                }
            }
            std::sort(boundaries.begin(), boundaries.end());
            boundaries.erase(std::unique(boundaries.begin(), boundaries.end()),
                             boundaries.end());
            const auto cellAt = [&](double amount) {
                const double x = std::clamp(
                    static_cast<double>(startX) + travelX * amount,
                    static_cast<double>(minX), static_cast<double>(maxX));
                const double z = std::clamp(
                    static_cast<double>(startZ) + travelZ * amount,
                    static_cast<double>(minZ), static_cast<double>(maxZ));
                const auto findCell = [&](float origin, std::size_t count,
                                          double coordinate) {
                    std::size_t low = 0;
                    std::size_t high = count;
                    while (low < high)
                    {
                        const std::size_t middle = low + (high - low) / 2;
                        const double sample = static_cast<double>(origin +
                            static_cast<float>(middle) * heightfield.spacing);
                        if (sample <= coordinate)
                            low = middle + 1;
                        else
                            high = middle;
                    }
                    return low == count ? count - 2 : low - 1;
                };
                const auto column = findCell(placement.x, heightfield.columns, x);
                const auto row = findCell(placement.z, heightfield.rows, z);
                return std::pair{column, row};
            };
            const auto cellBoundaries = boundaries;
            for (std::size_t index = 0; index + 1 < cellBoundaries.size(); ++index)
            {
                const double middle = (cellBoundaries[index] + cellBoundaries[index + 1]) * 0.5;
                const auto [column, row] = cellAt(middle);
                const double x0 = static_cast<double>(placement.x +
                    static_cast<float>(column) * heightfield.spacing);
                const double x1 = static_cast<double>(placement.x +
                    static_cast<float>(column + 1) * heightfield.spacing);
                const double z0 = static_cast<double>(placement.z +
                    static_cast<float>(row) * heightfield.spacing);
                const double z1 = static_cast<double>(placement.z +
                    static_cast<float>(row + 1) * heightfield.spacing);
                const double widthX = x1 - x0;
                const double widthZ = z1 - z0;
                if (widthX > 0.0 && widthZ > 0.0)
                {
                    const double fractionAtStart =
                        (static_cast<double>(startX) - x0) / widthX -
                        (static_cast<double>(startZ) - z0) / widthZ;
                    const double fractionTravel =
                        static_cast<double>(travelX) / widthX -
                        static_cast<double>(travelZ) / widthZ;
                    if (fractionTravel != 0.0)
                        addBoundary(-fractionAtStart / fractionTravel);
                }
            }
            std::sort(boundaries.begin(), boundaries.end());
            boundaries.erase(std::unique(boundaries.begin(), boundaries.end()),
                             boundaries.end());
            const float uphillLimit = std::tan(movement.maxUphillAngleRadians);
            bool blocked = false;
            for (std::size_t index = 0; index + 1 < boundaries.size(); ++index)
            {
                const double middle = (boundaries[index] + boundaries[index + 1]) * 0.5;
                const double x = startX + travelX * middle;
                const double z = startZ + travelZ * middle;
                const auto face = heightfieldGroundFace(heightfield, x, z, placement);
                if (face && face->normal.y > 0.0f)
                {
                    const float directionalGrade =
                        -(face->normal.x * travelX + face->normal.z * travelZ) /
                        (face->normal.y * travelLength);
                    if (directionalGrade > uphillLimit + 1e-5f)
                    {
                        blocked = true;
                        break;
                    }
                }
            }
            if (blocked)
            {
                transform.position.x = startX;
                transform.position.z = startZ;
            }
        }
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
