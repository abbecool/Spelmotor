#include "Spectator.hpp"
#include "TerrainBenchmark.hpp"

#include <SDL3/SDL.h>

#include <motor/ECS.hpp>
#include <motor/Engine.hpp>
#include <motor/CharacterMovement3D.hpp>
#include <motor/CharacterPhysics3D.hpp>
#include <motor/RenderDriver.hpp>
#include <motor/ViewFrustum3D.hpp>
#include <motor/render3d/Geometry3D.hpp>
#include <motor/render3d/ShadowCoverage3D.hpp>
#include <motor/render3d/WorldSubmission3D.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace
{
using Clock = std::chrono::steady_clock;
constexpr std::size_t sampleSide = 1001;
constexpr std::size_t chunkSide = 100;
constexpr std::size_t expectedChunks = 100;
constexpr std::uint64_t expectedTriangles = 2'000'000;
constexpr float terrainFarPlane = 2000.0f;
constexpr std::size_t terrainDrawables = expectedChunks + 1;
constexpr std::uint64_t terrainTriangles = expectedTriangles + 12;

motor::Vec3 terrainLightDirection(int direction)
{
    constexpr float horizontal = 0.5f;
    constexpr float vertical = 0.70710678f;
    constexpr motor::Vec3 directions[] = {
        {horizontal, vertical, horizontal}, {-horizontal, vertical, horizontal},
        {-horizontal, vertical, -horizontal}, {horizontal, vertical, -horizontal}};
    return directions[(direction % 4 + 4) % 4];
}

void renderSyntheticShadowDepth(motor::Renderer3D& renderer,
                                motor::MeshHandle plane,
                                motor::MeshHandle box,
                                int lightDirection,
                                const motor::Vec3& viewerPosition)
{
    const auto direction = terrainLightDirection(lightDirection);
    const motor::DirectionalShadowCoverage3D coverage;
    const auto lightViewProjection = coverage.lightViewProjection(
        viewerPosition, direction);

    renderer.beginShadowDepthPass(lightViewProjection);
    renderer.drawShadowDepth(plane,
                             motor::Mat4::scale({12.0f, 1.0f, 12.0f}));
    motor::CTransform3D raisedCaster;
    raisedCaster.position = {0.0f, 1.25f, 0.0f};
    raisedCaster.scale = {2.0f, 2.5f, 2.0f};
    renderer.drawShadowDepth(box, raisedCaster);
    renderer.endShadowDepthPass();
}

motor::Heightfield makeLandscape(std::size_t side = sampleSide)
{
    motor::Heightfield field;
    field.columns = side;
    field.rows = side;
    field.spacing = 1.0f;
    field.elevations.resize(side * side);
    for (std::size_t row = 0; row < side; ++row)
    {
        for (std::size_t column = 0; column < side; ++column)
        {
            const float x = static_cast<float>(column);
            const float z = static_cast<float>(row);
            float elevation =
                16.0f * std::sin(x * 0.0061f) * std::cos(z * 0.0048f) +
                7.0f * std::sin((x + z) * 0.0105f) +
                3.5f * std::cos((x - z) * 0.015f);
            // A broad synthetic walking course gives the template a known
            // level start, a 50-degree uphill face, and ample room to run.
            if (x >= 400.0f && x <= 600.0f &&
                z >= 400.0f && z <= 600.0f)
            {
                elevation = x < 500.0f ? 0.0f
                           : x < 520.0f ? (x - 500.0f) * 1.2f
                                        : 24.0f;
            }
            field.elevations[row * side + column] = elevation;
        }
    }
    return field;
}

motor::Color terrainColor(const motor::Heightfield& field,
                          std::size_t column, std::size_t row)
{
    const auto at = [&field](std::size_t x, std::size_t z) {
        return field.elevations[z * field.columns + x];
    };
    const auto left = column == 0 ? column : column - 1;
    const auto right = std::min(column + 1, field.columns - 1);
    const auto back = row == 0 ? row : row - 1;
    const auto front = std::min(row + 1, field.rows - 1);
    const float dx = (at(right, row) - at(left, row)) /
                     (static_cast<float>(right - left) * field.spacing + 1.0e-5f);
    const float dz = (at(column, front) - at(column, back)) /
                     (static_cast<float>(front - back) * field.spacing + 1.0e-5f);
    const float slope = std::clamp(std::sqrt(dx * dx + dz * dz) * 1.8f,
                                   0.0f, 1.0f);
    const float elevation = at(column, row);
    const float height = std::clamp((elevation + 27.0f) / 54.0f, 0.0f, 1.0f);
    // Low valleys are green, high ground is warm stone; slope adds a small
    // darkening that is computed from the same global samples at chunk seams.
    const float warm = std::clamp((height - 0.40f) * 1.65f, 0.0f, 1.0f);
    const float shade = 1.0f - 0.22f * slope;
    return {static_cast<std::uint8_t>((58.0f + 126.0f * warm) * shade),
            static_cast<std::uint8_t>((118.0f - 38.0f * warm) * shade),
            static_cast<std::uint8_t>((54.0f + 92.0f * warm) * shade), 255};
}

struct TerrainScene
{
    std::vector<motor::MeshHandle> meshes;
    std::vector<motor::EntityID> entities;
    double generationMs = 0.0;
    double colouringMs = 0.0;
    double uploadMs = 0.0;
    double entitySetupMs = 0.0;
    double disposalMs = 0.0;
};

void unloadTerrain(motor::Renderer3D& renderer, motor::ECS<>& world,
                   TerrainScene& scene);

TerrainScene loadTerrain(motor::Renderer3D& renderer,
                         const motor::Heightfield& field,
                         motor::ECS<>& world,
                         std::size_t cellsPerChunk = chunkSide)
{
    TerrainScene scene;
    const auto generationStart = Clock::now();
    auto chunks = motor::makeHeightfieldChunks(field, cellsPerChunk);
    // Check adjacent generated meshes in world coordinates before upload. The
    // chunk generator retains the shared edge sample in both meshes.
    const auto columns = (field.columns - 1 + cellsPerChunk - 1) / cellsPerChunk;
    const auto localVertex = [](const motor::TerrainChunk& chunk,
                                std::size_t index) -> const motor::Vertex3D& {
        return chunk.geometry.vertices.at(index);
    };
    for (std::size_t row = 0; row < (field.rows - 1 + cellsPerChunk - 1) / cellsPerChunk; ++row)
    {
        for (std::size_t column = 0; column + 1 < columns; ++column)
        {
            const auto& left = chunks[row * columns + column];
            const auto& right = chunks[row * columns + column + 1];
            const auto leftRows = static_cast<std::size_t>(
                std::lround((left.bounds.maximum.z - left.bounds.minimum.z) / field.spacing)) + 1;
            const auto leftColumns = static_cast<std::size_t>(
                std::lround((left.bounds.maximum.x - left.bounds.minimum.x) / field.spacing)) + 1;
            const auto rightColumns = static_cast<std::size_t>(
                std::lround((right.bounds.maximum.x - right.bounds.minimum.x) / field.spacing)) + 1;
            for (std::size_t z = 0; z < leftRows; ++z)
            {
                const auto& a = localVertex(left, z * leftColumns + leftColumns - 1).position;
                const auto& b = localVertex(right, z * rightColumns).position;
                if (a.y != b.y || left.placement.x + a.x != right.placement.x + b.x ||
                    left.placement.z + a.z != right.placement.z + b.z)
                    throw std::runtime_error("Adjacent terrain chunks have a mismatched shared border");
            }
        }
        if (row + 1 < (field.rows - 1 + cellsPerChunk - 1) / cellsPerChunk)
        {
            for (std::size_t column = 0; column < columns; ++column)
            {
                const auto& back = chunks[row * columns + column];
                const auto& front = chunks[(row + 1) * columns + column];
                const auto backColumns = static_cast<std::size_t>(
                    std::lround((back.bounds.maximum.x - back.bounds.minimum.x) / field.spacing)) + 1;
                const auto backRows = static_cast<std::size_t>(
                    std::lround((back.bounds.maximum.z - back.bounds.minimum.z) / field.spacing)) + 1;
                const auto frontColumns = static_cast<std::size_t>(
                    std::lround((front.bounds.maximum.x - front.bounds.minimum.x) / field.spacing)) + 1;
                for (std::size_t x = 0; x < backColumns; ++x)
                {
                    const auto& a = localVertex(back, (backRows - 1) * backColumns + x).position;
                    const auto& b = localVertex(front, x).position;
                    if (a.y != b.y || back.placement.x + a.x != front.placement.x + b.x ||
                        back.placement.z + a.z != front.placement.z + b.z)
                        throw std::runtime_error("Adjacent terrain chunks have a mismatched shared border");
                }
            }
        }
    }
    scene.generationMs = std::chrono::duration<double, std::milli>(
        Clock::now() - generationStart).count();
    scene.meshes.reserve(chunks.size());
    scene.entities.reserve(chunks.size());
    const auto colouringStart = Clock::now();
    for (auto& chunk : chunks)
    {
        const auto startColumn = static_cast<std::size_t>(chunk.placement.x / field.spacing + 0.5f);
        const auto startRow = static_cast<std::size_t>(chunk.placement.z / field.spacing + 0.5f);
        const auto columns = static_cast<std::size_t>(
            std::lround((chunk.bounds.maximum.x - chunk.bounds.minimum.x) / field.spacing)) + 1;
        const auto rows = static_cast<std::size_t>(
            std::lround((chunk.bounds.maximum.z - chunk.bounds.minimum.z) / field.spacing)) + 1;
        for (std::size_t row = 0; row < rows; ++row)
            for (std::size_t column = 0; column < columns; ++column)
                chunk.geometry.vertices[row * columns + column].color =
                    terrainColor(field, startColumn + column, startRow + row);
    }
    scene.colouringMs = std::chrono::duration<double, std::milli>(
        Clock::now() - colouringStart).count();
    try
    {
        for (auto& chunk : chunks)
        {
            const auto uploadStart = Clock::now();
            const auto mesh = renderer.createMesh(chunk.geometry);
            scene.uploadMs += std::chrono::duration<double, std::milli>(
                Clock::now() - uploadStart).count();
            scene.meshes.push_back(mesh);

            const auto entityStart = Clock::now();
            const auto entity = world.addEntity();
            scene.entities.push_back(entity);
            motor::CTransform3D transform;
            transform.position = chunk.placement;
            world.addComponent<motor::CTransform3D>(entity, transform);
            world.addComponent<motor::CMesh>(entity, mesh);
            world.addComponent<motor::CBounds3D>(
                entity, motor::CBounds3D{chunk.bounds.minimum, chunk.bounds.maximum});
            scene.entitySetupMs += std::chrono::duration<double, std::milli>(
                Clock::now() - entityStart).count();
        }
    }
    catch (...)
    {
        unloadTerrain(renderer, world, scene);
        throw;
    }
    const auto disposalStart = Clock::now();
    std::vector<motor::TerrainChunk>().swap(chunks);
    scene.disposalMs = std::chrono::duration<double, std::milli>(
        Clock::now() - disposalStart).count();
    return scene;
}

void unloadTerrain(motor::Renderer3D& renderer, motor::ECS<>& world,
                   TerrainScene& scene)
{
    for (auto entity : scene.entities)
        world.removeEntity(entity);
    for (auto mesh : scene.meshes)
        renderer.releaseMesh(mesh);
    scene = {};
}

enum class SceneMode { Playground, Terrain };

struct WalkingVisitor
{
    motor::ECS<> world;
    motor::EntityID entity{};
    bool initialized = false;
    bool active = false;
};

bool enterWalkingMode(WalkingVisitor& visitor,
                      example3d::SpectatorControls& spectator,
                      const motor::Heightfield& field)
{
    const auto ground = motor::heightfieldGroundHeight(
        field, spectator.position().x, spectator.position().z);
    if (!ground)
        return false;
    if (!visitor.initialized)
    {
        visitor.entity = visitor.world.addEntity();
        visitor.world.addComponent<motor::CTransform3D>(visitor.entity);
        visitor.world.addComponent<motor::CCharacterGravity3D>(visitor.entity);
        visitor.world.addComponent<motor::CCharacterMovement3D>(visitor.entity);
        visitor.initialized = true;
    }
    auto& transform = visitor.world.getComponent<motor::CTransform3D>(visitor.entity);
    transform.position = spectator.position();
    auto& gravity = visitor.world.getComponent<motor::CCharacterGravity3D>(visitor.entity);
    gravity.footOffset = 1.7f;
    gravity.verticalVelocity = 0.0f;
    transform.position.y = *ground + gravity.footOffset;
    gravity.grounded = true;
    visitor.active = true;
    spectator.setPosition(transform.position);
    return true;
}

void leaveWalkingMode(WalkingVisitor& visitor,
                      example3d::SpectatorControls& spectator)
{
    if (!visitor.active)
        return;
    spectator.setPosition(
        visitor.world.getComponent<motor::CTransform3D>(visitor.entity).position);
    visitor.active = false;
}

void updateWalkingMode(WalkingVisitor& visitor,
                       example3d::SpectatorControls& spectator,
                       const motor::Heightfield& field, float deltaSeconds)
{
    auto& movement = visitor.world.getComponent<motor::CCharacterMovement3D>(visitor.entity);
    movement.input = spectator.walkingInput();
    movement.running = spectator.fast();
    motor::updateHeightfieldCharacterMovement(
        visitor.world, field, deltaSeconds, spectator.yawRadians());
    const auto& transform = visitor.world.getComponent<motor::CTransform3D>(visitor.entity);
    spectator.setPosition(transform.position);
}

void verifyWalkingDemo(const motor::Heightfield& field)
{
    constexpr float pi = 3.14159265358979323846f;
    example3d::SpectatorControls spectator;
    spectator.setPosition({480.0f, 90.0f, 530.0f});
    WalkingVisitor visitor;
    if (!enterWalkingMode(visitor, spectator, field))
        throw std::runtime_error("Walking mode did not accept a position over synthetic ground");
    const auto ground = motor::heightfieldGroundHeight(field, 480.0f, 530.0f);
    const auto& landed = visitor.world.getComponent<motor::CTransform3D>(visitor.entity);
    const auto& gravity = visitor.world.getComponent<motor::CCharacterGravity3D>(visitor.entity);
    if (!ground || std::abs(landed.position.y - (*ground + 1.7f)) > 1.0e-4f ||
        !gravity.grounded || landed.position.x != 480.0f || landed.position.z != 530.0f)
        throw std::runtime_error("Flight-to-walk did not land at eye height in place");

    auto& movement = visitor.world.getComponent<motor::CCharacterMovement3D>(visitor.entity);
    movement.input = {1.0f, 0.0f};
    movement.running = false;
    motor::updateHeightfieldCharacterMovement(visitor.world, field, 0.5f, 0.0f);
    const float walked = visitor.world.getComponent<motor::CTransform3D>(visitor.entity).position.x;
    visitor.world.getComponent<motor::CTransform3D>(visitor.entity).position.x = 480.0f;
    movement.running = true;
    motor::updateHeightfieldCharacterMovement(visitor.world, field, 0.5f, 0.0f);
    const float ran = visitor.world.getComponent<motor::CTransform3D>(visitor.entity).position.x;
    if (std::abs(walked - 480.75f) > 1.0e-4f ||
        std::abs(ran - 482.0f) > 1.0e-4f)
        throw std::runtime_error("Walking and running did not use their configured speeds");

    visitor.world.getComponent<motor::CTransform3D>(visitor.entity).position =
        {499.5f, 1.7f, 530.0f};
    auto& slopeGravity = visitor.world.getComponent<motor::CCharacterGravity3D>(visitor.entity);
    slopeGravity.grounded = true;
    movement.input = {0.0f, 1.0f};
    movement.running = false;
    motor::updateHeightfieldCharacterMovement(visitor.world, field, 1.0f, pi / 2.0f);
    const auto blocked = visitor.world.getComponent<motor::CTransform3D>(visitor.entity).position;
    if (blocked.x != 499.5f || blocked.z != 530.0f || !slopeGravity.grounded)
        throw std::runtime_error("The 50-degree course face did not block uphill travel");

    visitor.world.getComponent<motor::CTransform3D>(visitor.entity).position =
        {510.0f, 13.7f, 530.0f};
    slopeGravity.grounded = true;
    movement.input = {0.0f, 1.0f};
    motor::updateHeightfieldCharacterMovement(visitor.world, field, 0.5f, 0.0f);
    const auto crossSlope = visitor.world.getComponent<motor::CTransform3D>(visitor.entity).position;
    movement.input = {0.0f, 1.0f};
    motor::updateHeightfieldCharacterMovement(visitor.world, field, 0.5f, -pi / 2.0f);
    const auto downhill = visitor.world.getComponent<motor::CTransform3D>(visitor.entity).position;
    if (crossSlope.z >= 530.0f || downhill.x >= 510.0f || !slopeGravity.grounded)
        throw std::runtime_error("Cross-slope or downhill travel was blocked on the steep face");

    std::vector<float> thresholdSamples;
    thresholdSamples.reserve(16);
    for (int row = 0; row < 4; ++row)
        for (int column = 0; column < 4; ++column)
            thresholdSamples.push_back(static_cast<float>(column));
    const motor::Heightfield threshold{4, 4, thresholdSamples, 1.0f};
    WalkingVisitor thresholdVisitor;
    example3d::SpectatorControls thresholdSpectator;
    thresholdSpectator.setPosition({1.5f, 2.7f, 1.5f});
    if (!enterWalkingMode(thresholdVisitor, thresholdSpectator, threshold))
        throw std::runtime_error("The 45-degree threshold fixture did not accept walking mode");
    auto& thresholdMovement = thresholdVisitor.world.getComponent<motor::CCharacterMovement3D>(thresholdVisitor.entity);
    thresholdMovement.input = {0.0f, 1.0f};
    motor::updateHeightfieldCharacterMovement(thresholdVisitor.world, threshold, 0.5f, pi / 2.0f);
    if (thresholdVisitor.world.getComponent<motor::CTransform3D>(thresholdVisitor.entity).position.x <= 1.5f)
        throw std::runtime_error("The walk demo blocked uphill travel at the 45-degree threshold");

    visitor.world.getComponent<motor::CTransform3D>(visitor.entity).position =
        {999.0f, 1.7f, 530.0f};
    slopeGravity.grounded = true;
    movement.input = {1.0f, 0.0f};
    motor::updateHeightfieldCharacterMovement(visitor.world, field, 1.0f, 0.0f);
    const auto edge = visitor.world.getComponent<motor::CTransform3D>(visitor.entity).position;
    if (edge.x != 1000.0f || !slopeGravity.grounded)
        throw std::runtime_error("Walking did not stop at the Heightfield outer edge");

    const auto walkPosition = visitor.world.getComponent<motor::CTransform3D>(visitor.entity).position;
    leaveWalkingMode(visitor, spectator);
    const auto flight = spectator.position();
    if (visitor.active || flight.x != walkPosition.x ||
        flight.y != walkPosition.y || flight.z != walkPosition.z)
        throw std::runtime_error("Returning to flight did not preserve visitor position");
}

std::size_t drawScene(motor::Engine& game, motor::ECS<>& world,
                      example3d::SpectatorControls& spectator,
                      SceneMode mode, bool culling,
                      motor::MeshHandle raisedObject, int lightDirection,
                      bool includeRaisedObject = true,
                      bool shadowsEnabled = true)
{
    auto& renderer = game.renderer3D();
    auto camera = spectator.camera();
    const bool inTerrain = mode == SceneMode::Terrain;
    motor::CTransform3D raised;
    raised.position = {500.0f, 34.0f, 430.0f};
    raised.scale = {8.0f, 8.0f, 8.0f};
    if (inTerrain)
    {
        camera.setPerspective(60.0f, 0.1f, terrainFarPlane);
        const motor::DirectionalShadowCoverage3D coverage;
        const auto lightViewProjection = coverage.lightViewProjection(
            spectator.position(), terrainLightDirection(lightDirection));
        renderer.beginShadowDepthPass(lightViewProjection);
        for (const auto& [entity, mesh, transform] :
             world.constView<motor::CMesh, motor::CTransform3D>())
        {
            (void)entity;
            renderer.drawShadowDepth(mesh.mesh, transform);
        }
        if (includeRaisedObject)
            renderer.drawShadowDepth(raisedObject, raised);
        renderer.endShadowDepthPass();
    }
    renderer.beginPass();
    renderer.setCamera(camera);
    std::size_t visibleChunks = 0;
    if (inTerrain)
    {
        const auto size = game.window().pixelSize();
        const motor::ViewFrustum3D frustum(camera, size.w, size.h);
        motor::Material3D lit;
        lit.lightingEnabled = true;
        lit.shadowsEnabled = shadowsEnabled;
        lit.lightDirection = terrainLightDirection(lightDirection);
        for (const auto& [entity, mesh, transform] :
             world.constView<motor::CMesh, motor::CTransform3D>())
        {
            if (culling && world.hasComponent<motor::CBounds3D>(entity))
            {
                const auto& bounds = world.getComponent<motor::CBounds3D>(entity);
                if (!frustum.intersects({bounds.minimum, bounds.maximum}, transform))
                    continue;
            }
            ++visibleChunks;
            renderer.draw(mesh.mesh, transform, lit);
        }
        if (includeRaisedObject)
            renderer.draw(raisedObject, raised, lit);
    }
    else
    {
        motor::submitWorld3D(world, renderer);
    }
    renderer.endPass();
    return visibleChunks;
}

void switchScene(motor::Renderer3D& renderer, motor::ECS<>& terrain,
                 TerrainScene& terrainScene, bool& inTerrain,
                 example3d::SpectatorControls& spectator,
                 const motor::Heightfield& field, bool enterTerrain,
                 motor::Window& window)
{
    if (enterTerrain == inTerrain)
        return;
    if (enterTerrain)
    {
        terrainScene = loadTerrain(renderer, field, terrain);
        spectator.setPosition({480.0f, 90.0f, 530.0f});
        inTerrain = true;
        window.setWindowTitle("motor minimal 3D Game | Terrain");
    }
    else
    {
        unloadTerrain(renderer, terrain, terrainScene);
        spectator.setPosition({0.0f, 1.5f, 1.0f});
        inTerrain = false;
        window.setWindowTitle("motor minimal 3D Game | Playground");
    }
}

void presentStatus(motor::Engine& game, bool hasHudFont,
                   const std::string& hudFontName, const std::string& status,
                   int gameFps, bool inTerrain, bool walking, int lightDirection,
                   bool shadowPreview = false)
{
    if (hasHudFont)
    {
        auto& hud = game.renderer();
        hud.fillRect({12.0f, 12.0f, 640.0f, 190.0f}, {0, 0, 0, 190});
        hud.drawText({"Click: capture | T: scene | F: walk/flight | C: cull | L: light | P: depth",
                      hudFontName, {20.0f, 18.0f, 610.0f, 22.0f},
                      {255, 255, 255, 255}});
        hud.drawText({"W/S: forward/back    A/D: strafe", hudFontName,
                      {20.0f, 48.0f, 420.0f, 22.0f}, {255, 255, 255, 255}});
        hud.drawText({"Space/Shift: rise/descend    Mouse: look    Esc: release",
                      hudFontName, {20.0f, 78.0f, 610.0f, 22.0f},
                      {255, 255, 255, 255}});
        hud.drawText({inTerrain ? (walking ? "Walking: 1.5 m/s | hold Ctrl: run at 4 m/s"
                                            : "Terrain flight: 10 m/s | hold Ctrl: 50 m/s")
                                : "Playground flight: 5 m/s",
                      hudFontName, {20.0f, 108.0f, 610.0f, 22.0f},
                      {255, 255, 255, 255}});
        hud.drawText({status, hudFontName, {20.0f, 138.0f, 620.0f, 22.0f},
                      {255, 255, 255, 255}});
        game.endFrame([&hud, fontName = hudFontName, gameFps](int) {
            hud.drawText({"FPS: " + std::to_string(gameFps), fontName,
                          {550.0f, 18.0f, 85.0f, 22.0f},
                          {255, 255, 255, 255}});
        });
    }
    else
    {
        game.window().setWindowTitle("motor minimal 3D Game | " + status +
                                     " | shadow preview " +
                                     (shadowPreview ? "on" : "off") + " | " +
                                     std::to_string(gameFps) + " FPS" +
                                     (walking ? " | WALKING (F: flight)" : " | FLIGHT (F: walk)"));
        game.endFrame();
    }
}

int shadowPreviewSize(int width, int height)
{
    if (width <= 24 || height <= 24)
        return 0;
    return std::min({160, width - 24, height - 24});
}

void drawShadowPreview(motor::Engine& game, motor::Renderer3D& renderer,
                       example3d::SpectatorControls& spectator,
                       motor::MeshHandle plane, motor::MeshHandle box,
                       int lightDirection, bool terrainScene)
{
    if (!terrainScene)
        renderSyntheticShadowDepth(renderer, plane, box, lightDirection,
                                   spectator.position());
    const auto size = game.window().pixelSize();
    const int previewSize = shadowPreviewSize(size.w, size.h);
    if (previewSize == 0)
        return;
    renderer.setCamera(spectator.camera());
    renderer.beginPass();
    renderer.drawShadowDepthPreview(size.w - previewSize - 12, 12,
                                    previewSize, previewSize);
    renderer.endPass();
}

std::size_t changedRgbPixels(const std::vector<unsigned char>& first,
                             const std::vector<unsigned char>& second)
{
    if (first.size() != second.size())
        throw std::invalid_argument("Framebuffer captures must have equal byte lengths");
    std::size_t changed = 0;
    for (std::size_t offset = 0; offset + 2 < first.size(); offset += 4)
        if (first[offset] != second[offset] ||
            first[offset + 1] != second[offset + 1] ||
            first[offset + 2] != second[offset + 2])
            ++changed;
    return changed;
}

bool hasNonUniformShadowPreview(const std::vector<unsigned char>& pixels,
                                int width, int height)
{
    const int previewSize = std::min({160, width - 24, height - 24});
    if (previewSize < 24 || pixels.size() !=
            static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4)
        return false;
    const int left = width - previewSize - 12;
    constexpr int top = 12;
    int minimum = 255;
    int maximum = 0;
    for (int y = top; y < top + previewSize; ++y)
        for (int x = left; x < left + previewSize; ++x)
        {
            const auto offset = static_cast<std::size_t>((y * width + x) * 4);
            minimum = std::min(minimum, static_cast<int>(pixels[offset]));
            maximum = std::max(maximum, static_cast<int>(pixels[offset]));
        }
    return maximum - minimum > 20;
}

void verifyShadowCoverageFlight()
{
    const motor::DirectionalShadowCoverage3D coverage;
    constexpr motor::Vec3 lightDirection{0.4f, 0.9f, 0.0f};
    const auto interior = coverage.lightViewProjection(
        {0.0f, 70.0f, 80.0f}, lightDirection);
    const auto boundary = coverage.lightViewProjection(
        {0.0f, 70.0f, 140.0f}, lightDirection);
    const auto outside = coverage.lightViewProjection(
        {0.0f, 70.0f, 160.0f}, lightDirection);
    const auto higher = coverage.lightViewProjection(
        {0.0f, 350.0f, 120.0f}, lightDirection);
    const auto differs = [](const motor::Mat4& left, const motor::Mat4& right) {
        return left.elements != right.elements;
    };
    if (!differs(interior, boundary) || !differs(boundary, outside))
        throw std::runtime_error(
            "Shadow coverage did not follow the spectator across the 300 m boundary");
    if (!differs(higher, interior))
        throw std::runtime_error(
            "Changing spectator altitude did not update shadow coverage");
}

void verifySyntheticShadowRendering(motor::Engine& game,
                                    motor::Renderer3D& renderer,
                                    example3d::SpectatorControls& spectator,
                                    motor::MeshHandle plane,
                                    motor::MeshHandle box)
{
    constexpr float receiverExtent = 12.0f;
    motor::Camera3D camera;
    camera.setPosition({0.0f, 5.0f, 10.0f});
    camera.setPerspective(24.0f, 0.1f, 100.0f);
    camera.lookAt({0.0f, 0.0f, 0.0f});
    const motor::DirectionalShadowCoverage3D coverage;
    const auto lightViewProjection = coverage.lightViewProjection(
        camera.position(), {10.0f, 3.0f, 0.0f});
    const auto receiver = motor::Mat4::scale(
        {receiverExtent, 1.0f, receiverExtent});

    const auto renderReceiver = [&](bool shadowsEnabled, float casterX) {
        return example3d::renderPose(
            game, spectator, camera.position(), false,
            [&](bool) {
                renderer.beginShadowDepthPass(lightViewProjection);
                renderer.drawShadowDepth(plane, receiver);
                motor::CTransform3D caster;
                caster.position = {casterX, 1.25f, 0.0f};
                caster.scale = {1.0f, 2.5f, 1.0f};
                renderer.drawShadowDepth(box, caster);
                renderer.endShadowDepthPass();

                renderer.setCamera(camera);
                renderer.beginPass();
                motor::Material3D material;
                material.lightingEnabled = true;
                material.shadowsEnabled = shadowsEnabled;
                material.ambient = 0.25f;
                material.directional = 0.75f;
                material.lightDirection = {0.957826f, 0.287348f, 0.0f};
                renderer.draw(plane, receiver, material);
                renderer.endPass();
            });
    };

    const auto unshadowed = renderReceiver(false, 6.0f);
    const auto shadowed = renderReceiver(true, 6.0f);
    if (changedRgbPixels(unshadowed, shadowed) < 80)
        throw std::runtime_error("Synthetic off-camera box did not shadow the visible receiver");
    const auto moved = renderReceiver(true, 7.5f);
    if (changedRgbPixels(shadowed, moved) < 80)
        throw std::runtime_error("Moving the synthetic box did not move its receiver shadow");
}

void runSmoke(motor::Engine& game, motor::Renderer3D& renderer,
              motor::ECS<>& playground, motor::ECS<>& terrain,
              example3d::SpectatorControls& spectator,
              const motor::Heightfield& field, motor::MeshHandle raisedObject,
              motor::MeshHandle plane,
              bool hasHudFont,
              const std::string& hudFontName)
{
    if (shadowPreviewSize(24, 100) != 0 || shadowPreviewSize(100, 24) != 0 ||
        shadowPreviewSize(25, 100) != 1 || shadowPreviewSize(100, 25) != 1)
        throw std::runtime_error("shadow preview sizing mishandled its viewport guard");
    if (renderer.shadowDepthTargetSize() != std::pair<int, int>{4096, 4096})
        throw std::runtime_error("Shadow depth target did not start at 4096 by 4096");
    verifyWalkingDemo(field);
    bool inTerrain = false;
    TerrainScene scene;
    verifySyntheticShadowRendering(game, renderer, spectator, plane, raisedObject);
    verifyShadowCoverageFlight();
    for (int cycle = 0; cycle < 2; ++cycle)
    {
        switchScene(renderer, terrain, scene, inTerrain, spectator, field, true,
                    game.window());
        if (scene.entities.size() != expectedChunks ||
            terrain.ViewEntities<motor::CMesh, motor::CTransform3D>().size() != expectedChunks)
            throw std::runtime_error("Terrain Scene must have one entity per chunk");
        spectator.setPosition({500.0f, 90.0f, 530.0f});
        const auto previewOff = example3d::renderPose(
            game, spectator, spectator.position(), false,
            [&](bool) { drawScene(game, terrain, spectator, SceneMode::Terrain,
                                  false, raisedObject, 0); });
        const auto previewOn = example3d::renderPose(
            game, spectator, spectator.position(), false,
            [&](bool) {
                drawScene(game, terrain, spectator, SceneMode::Terrain,
                          false, raisedObject, 0);
                drawShadowPreview(game, renderer, spectator, plane,
                                  raisedObject, 0, true);
            });
        const auto drawable = game.window().pixelSize();
        if (!hasNonUniformShadowPreview(previewOn, drawable.w, drawable.h))
            throw std::runtime_error("Terrain shadow preview did not contain internal depth variation");
        const auto unshadowedTerrain = example3d::renderPose(
            game, spectator, spectator.position(), false,
            [&](bool) { drawScene(game, terrain, spectator, SceneMode::Terrain,
                                  false, raisedObject, 0, true, false); });
        if (changedRgbPixels(previewOff, unshadowedTerrain) < 20)
            throw std::runtime_error("Terrain lighting did not apply its shadow map with preview disabled");
        const auto changedLight = example3d::renderPose(
            game, spectator, spectator.position(), false,
            [&](bool) { drawScene(game, terrain, spectator, SceneMode::Terrain,
                                  false, raisedObject, 1); });
        if (changedRgbPixels(previewOff, changedLight) < 20)
            throw std::runtime_error("Changing terrain light did not update the current shadowed frame");
        const auto movedView = example3d::renderPose(
            game, spectator, {500.0f, 90.0f, 531.0f}, false,
            [&](bool) { drawScene(game, terrain, spectator, SceneMode::Terrain,
                                  false, raisedObject, 0); });
        if (changedRgbPixels(previewOff, movedView) < 20)
            throw std::runtime_error("Moving the terrain view did not update its live shadowed frame");
        const auto restoredView = example3d::renderPose(
            game, spectator, {500.0f, 90.0f, 530.0f}, false,
            [&](bool) { drawScene(game, terrain, spectator, SceneMode::Terrain,
                                  false, raisedObject, 0); });
        if (previewOff != restoredView)
            throw std::runtime_error("Returning the terrain view reproduced a stale shadow frame");
        game.beginFrame({91, 174, 218, 255});
        drawScene(game, terrain, spectator, SceneMode::Terrain, false, raisedObject, 0);
        drawShadowPreview(game, renderer, spectator, plane,
                          raisedObject, 0, true);
        const auto stats = renderer.stats();
        if (stats.drawCalls != terrainDrawables || stats.triangles != terrainTriangles)
            throw std::runtime_error("OpenGL terrain draw totals did not include chunks and raised object");
        presentStatus(game, hasHudFont, hudFontName, "Terrain smoke | culling off", 0, true, false, 0);

        spectator.setPosition({500.0f, 90.0f, 500.0f});
        game.beginFrame({91, 174, 218, 255});
        drawScene(game, terrain, spectator, SceneMode::Terrain, true, raisedObject, 1);
        const auto culled = renderer.stats();
        if (culled.drawCalls <= 1 || culled.drawCalls >= terrainDrawables)
            throw std::runtime_error("Terrain frustum smoke did not filter off-screen chunks");
        presentStatus(game, hasHudFont, hudFontName, "Terrain smoke | culling on", 0, true, false, 1);

        const auto north = example3d::renderPose(
            game, spectator, {500.0f, 90.0f, 530.0f}, false,
            [&](bool useCulling) {
                drawScene(game, terrain, spectator, SceneMode::Terrain,
                          useCulling, raisedObject, 0);
            });
        const auto west = example3d::renderPose(
            game, spectator, {500.0f, 90.0f, 530.0f}, false,
            [&](bool useCulling) {
                drawScene(game, terrain, spectator, SceneMode::Terrain,
                          useCulling, raisedObject, 1);
            });
        if (!example3d::containsTerrainPixel(north) || north == west)
            throw std::runtime_error("Changing terrain light direction did not change visible pixels");
        const auto terrainWithoutRaisedObject = example3d::renderPose(
            game, spectator, {500.0f, 90.0f, 530.0f}, false,
            [&](bool useCulling) {
                drawScene(game, terrain, spectator, SceneMode::Terrain,
                          useCulling, raisedObject, 0, false);
            });
        if (north == terrainWithoutRaisedObject)
            throw std::runtime_error("Raised terrain box did not change visible pixels");

        switchScene(renderer, terrain, scene, inTerrain, spectator, field, false,
                    game.window());
        if (!terrain.ViewEntities<motor::CMesh, motor::CTransform3D>().empty())
            throw std::runtime_error("Terrain Scene entities survived a switch to playground");
        game.beginFrame({91, 174, 218, 255});
        drawScene(game, playground, spectator, SceneMode::Playground, false, raisedObject, 0);
        if (renderer.stats().drawCalls != 11)
            throw std::runtime_error("Playground did not restore its 11 drawables");
        presentStatus(game, hasHudFont, hudFontName, "Playground smoke", 0, false, false, 0);
    }
    switchScene(renderer, terrain, scene, inTerrain, spectator, field, true,
                game.window());
    unloadTerrain(renderer, terrain, scene);
    std::cout << "GL smoke passed: walking landing and mode changes, 1.5/4 m/s "
                 "walking/running, 45-degree threshold, blocked 50-degree climb, "
                 "downhill and cross-slope travel, bounded edge and flight return; "
                 "shared borders, two terrain draw cycles with 100 "
                 "chunks plus a raised box (2,000,012 triangles), directional light "
                 "pixel comparison, off-camera and moving box-shadow receiver checks, "
                 "4096-square shadow depth preview, two culled views, "
                 "two playground returns, and terrain shutdown.\n";
}

int runBenchmark(motor::Engine& game, motor::Renderer3D& renderer,
                 motor::ECS<>& terrain, const motor::Heightfield& large,
                 motor::MeshHandle raisedObject, double largeSampleGenerationMs)
{
    const auto size = game.window().pixelSize();
    if (size.w != 1920 || size.h != 1080)
        throw std::runtime_error("benchmark requires a 1920x1080 drawable; got " +
                                 std::to_string(size.w) + "x" + std::to_string(size.h));
    if (!SDL_GL_SetSwapInterval(0))
        throw std::runtime_error(std::string("could not disable OpenGL vsync: ") + SDL_GetError());

    const auto runArea = [&](const char* name, const motor::Heightfield& field,
                             std::size_t cellsPerChunk, motor::Vec3 position,
                             double sampleGenerationMs) {
        auto scene = loadTerrain(renderer, field, terrain, cellsPerChunk);
        std::cout << name << " setup: side=" << field.columns << " samples, "
                  << scene.entities.size() << " chunks, samplesMs="
                  << sampleGenerationMs << " chunkGeometryMs=" << scene.generationMs
                  << " colouringMs=" << scene.colouringMs << " uploadMs="
                  << scene.uploadMs << " ecsMs=" << scene.entitySetupMs
                  << " cpuGeometryDisposeMs=" << scene.disposalMs << '\n';
        example3d::SpectatorControls spectator;
        const float radius = field.columns == 101 ? 20.0f : 200.0f;
        const auto draw = [&](bool useCulling) {
            drawScene(game, terrain, spectator, SceneMode::Terrain, useCulling,
                      raisedObject, 0);
        };
        const auto unfiltered = example3d::runBenchmarkMode(
            game, spectator, position, radius, false, draw);
        const auto filtered = example3d::runBenchmarkMode(
            game, spectator, position, radius, true, draw);
        if (scene.entities.size() > 1 &&
            filtered.totalDrawCalls >= unfiltered.totalDrawCalls)
            throw std::runtime_error(std::string(name) +
                                     " filtering did not reduce terrain submissions");
        constexpr int checkedPoses[] = {0, 60, 120, 180};
        for (const int pose : checkedPoses)
        {
            const auto positionAtPose = example3d::flightPosition(position, radius, pose);
            const auto plainPixels = example3d::renderPose(
                game, spectator, positionAtPose, false, draw);
            const auto culledPixels = example3d::renderPose(
                game, spectator, positionAtPose, true, draw);
            if (!example3d::containsTerrainPixel(plainPixels))
                throw std::runtime_error(std::string(name) +
                                         " fixed flight pose rendered no terrain pixels");
            if (plainPixels != culledPixels)
                throw std::runtime_error(std::string(name) +
                                         " culling changed pixels at a fixed flight pose");
        }
        std::cout << name << " pixel check: four nonblank flight poses matched; "
                  << "avg draws=" << static_cast<double>(unfiltered.totalDrawCalls) /
                                       unfiltered.frameTimesMs.size()
                  << " filtered=" << static_cast<double>(filtered.totalDrawCalls) /
                                       filtered.frameTimesMs.size() << '\n';
        example3d::printBenchmarkResult("  unfiltered", unfiltered, scene.entities.size());
        example3d::printBenchmarkResult("  filtered", filtered, scene.entities.size());
        unloadTerrain(renderer, terrain, scene);
    };

    std::cout << "GL benchmark: uncapped, vsync off, 1920x1080, 30 warmup + "
                 "240 measured frames per mode.\n";
    const auto smallStart = Clock::now();
    const auto small = makeLandscape(101);
    const double smallSampleGenerationMs = std::chrono::duration<double, std::milli>(
        Clock::now() - smallStart).count();
    runArea("100m square", small, 100, {50.0f, 30.0f, 80.0f},
            smallSampleGenerationMs);
    runArea("1km square", large, 100, {500.0f, 90.0f, 800.0f},
            largeSampleGenerationMs);
    return 0;
}
} // namespace

int main(int argc, char** argv)
{
    const bool smoke = argc > 1 && std::string(argv[1]) == "--smoke";
    const bool benchmark = argc > 1 && std::string(argv[1]) == "--benchmark";
    const bool disableFont = (argc > 2 && std::string(argv[2]) == "--no-font") ||
                             (argc > 1 && std::string(argv[1]) == "--no-font");
    motor::EngineConfig config;
    config.title = "motor minimal 3D Game | Playground";
    config.width = benchmark ? 1920 : 960;
    config.height = benchmark ? 1080 : 600;
    config.framerate = (smoke || benchmark) ? 0 : config.framerate;
    config.driver = motor::RenderDriver::OpenGL;
    motor::Engine game(config);

    motor::ECS<> playground;
    motor::ECS<> terrain;
    auto& renderer = game.renderer3D();
    auto drawableSize = game.window().pixelSize();
    if (drawableSize.w > 0 && drawableSize.h > 0)
        game.renderer().onWindowResized(drawableSize.w, drawableSize.h);
    std::filesystem::path hudFontPath = "assets/Minecraft.ttf";
    if (!std::filesystem::exists(hudFontPath) && argc > 0)
    {
        const auto besideExecutable =
            std::filesystem::absolute(argv[0]).parent_path() / "assets" /
            "Minecraft.ttf";
        if (std::filesystem::exists(besideExecutable))
            hudFontPath = besideExecutable;
    }
    constexpr char hudFontName[] = "spectator-hud";
    const bool hasHudFont = !disableFont && std::filesystem::exists(hudFontPath);
    if (hasHudFont)
        game.renderer().loadFont(hudFontName, hudFontPath.string(), 20);
    else if (!smoke || disableFont)
        std::cerr << "HUD font unavailable; title statistics and flight controls remain active.\n";

    const auto box = renderer.createBox();
    const auto plane = renderer.createPlane();
    example3d::populateWorld(playground, box, plane);
    const auto landscapeStart = Clock::now();
    const motor::Heightfield landscape = makeLandscape();
    const double landscapeGenerationMs = std::chrono::duration<double, std::milli>(
        Clock::now() - landscapeStart).count();

    example3d::SpectatorControls spectator;
    TerrainScene terrainScene;
    WalkingVisitor visitor;
    bool inTerrain = false;
    bool culling = false;
    int lightDirection = 0;
    if (smoke)
    {
        runSmoke(game, renderer, playground, terrain, spectator, landscape, box,
                 plane, hasHudFont, hudFontName);
        return 0;
    }
    if (benchmark)
    {
        const auto status = runBenchmark(game, renderer, terrain, landscape, box,
                                         landscapeGenerationMs);
        return status;
    }

    float fpsElapsed = 0.0f;
    int fpsFrames = 0;
    int gameFps = 0;
    bool running = true;
    bool shadowPreview = false;
    while (running)
    {
        while (const auto event = game.window().pollEvent())
        {
            if (event->type == motor::InputEvent::Type::Quit)
            {
                running = false;
                continue;
            }
            if (event->type == motor::InputEvent::Type::Press &&
                event->code == motor::InputCode::T)
            {
                leaveWalkingMode(visitor, spectator);
                switchScene(renderer, terrain, terrainScene, inTerrain, spectator,
                            landscape, !inTerrain, game.window());
                continue;
            }
            if (event->type == motor::InputEvent::Type::Press &&
                event->code == motor::InputCode::F)
            {
                if (inTerrain)
                {
                    if (visitor.active)
                        leaveWalkingMode(visitor, spectator);
                    else if (!enterWalkingMode(visitor, spectator, landscape))
                        std::cerr << "Walking mode requires a position inside the terrain.\n";
                }
                continue;
            }
            if (event->type == motor::InputEvent::Type::Press &&
                event->code == motor::InputCode::C)
            {
                culling = !culling;
                continue;
            }
            if (event->type == motor::InputEvent::Type::Press &&
                event->code == motor::InputCode::L)
            {
                lightDirection = (lightDirection + 1) % 4;
                continue;
            }
            if (event->type == motor::InputEvent::Type::Press &&
                event->code == motor::InputCode::P)
            {
                shadowPreview = !shadowPreview;
                continue;
            }
            const bool captureChanged = spectator.handle(*event);
            if (captureChanged)
                game.window().setMouseCapture(spectator.captured());
        }

        game.beginFrame({91, 174, 218, 255});
        const auto currentSize = game.window().pixelSize();
        if (currentSize.w > 0 && currentSize.h > 0 &&
            (currentSize.w != drawableSize.w || currentSize.h != drawableSize.h))
        {
            game.renderer().onWindowResized(currentSize.w, currentSize.h);
            drawableSize = currentSize;
        }
        if (visitor.active)
            updateWalkingMode(visitor, spectator, landscape, game.deltaSeconds());
        else
            spectator.update(game.deltaSeconds(), inTerrain ? 10.0f : 5.0f,
                             inTerrain && spectator.fast());
        if (game.deltaSeconds() > 0.0f)
        {
            fpsElapsed += game.deltaSeconds();
            ++fpsFrames;
            if (fpsElapsed >= 1.0f)
            {
                gameFps = static_cast<int>(fpsFrames / fpsElapsed);
                fpsElapsed = 0.0f;
                fpsFrames = 0;
            }
        }
        const auto visible = drawScene(game, inTerrain ? terrain : playground, spectator,
                                       inTerrain ? SceneMode::Terrain : SceneMode::Playground,
                                       culling, box, lightDirection);
        if (shadowPreview)
            drawShadowPreview(game, renderer, spectator, plane, box,
                              lightDirection, inTerrain);
        const auto stats = renderer.stats();
        const auto loaded = inTerrain ? terrainScene.entities.size() : 0;
        const std::string statsLine = inTerrain
            ? "Terrain loaded " + std::to_string(loaded) + " | visible " +
                  std::to_string(visible) + " | draws " +
                  std::to_string(stats.drawCalls) + " | triangles " +
                  std::to_string(stats.triangles) + " | gen " +
                  std::to_string(static_cast<int>(terrainScene.generationMs)) +
                  "ms upload " + std::to_string(static_cast<int>(terrainScene.uploadMs)) + "ms"
            : "Playground | draws " + std::to_string(stats.drawCalls) +
                  " | triangles " + std::to_string(stats.triangles);
        presentStatus(game, hasHudFont, hudFontName, statsLine, gameFps, inTerrain,
                      visitor.active, lightDirection, shadowPreview);
    }
    unloadTerrain(renderer, terrain, terrainScene);
    return 0;
}
