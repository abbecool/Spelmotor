#include "Spectator.hpp"

#include <motor/ECS.hpp>
#include <motor/Engine.hpp>
#include <motor/RenderDriver.hpp>
#include <motor/ViewFrustum3D.hpp>
#include <motor/render3d/Geometry3D.hpp>
#include <motor/render3d/WorldSubmission3D.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace
{
using Clock = std::chrono::steady_clock;
constexpr std::size_t sampleSide = 1001;
constexpr std::size_t chunkSide = 100;
constexpr std::size_t expectedChunks = 100;
constexpr std::uint64_t expectedTriangles = 2'000'000;
constexpr float terrainFarPlane = 2000.0f;

motor::Heightfield makeLandscape()
{
    motor::Heightfield field;
    field.columns = sampleSide;
    field.rows = sampleSide;
    field.spacing = 1.0f;
    field.elevations.resize(sampleSide * sampleSide);
    for (std::size_t row = 0; row < sampleSide; ++row)
    {
        for (std::size_t column = 0; column < sampleSide; ++column)
        {
            const float x = static_cast<float>(column);
            const float z = static_cast<float>(row);
            field.elevations[row * sampleSide + column] =
                16.0f * std::sin(x * 0.0061f) * std::cos(z * 0.0048f) +
                7.0f * std::sin((x + z) * 0.0105f) +
                3.5f * std::cos((x - z) * 0.015f);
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

void addEntity(motor::ECS<>& world, motor::MeshHandle mesh,
               motor::Vec3 position, motor::Vec3 scale)
{
    const auto entity = world.addEntity();
    motor::CTransform3D transform;
    transform.position = position;
    transform.scale = scale;
    world.addComponent<motor::CTransform3D>(entity, transform);
    world.addComponent<motor::CMesh>(entity, mesh);
}

struct TerrainScene
{
    std::vector<motor::MeshHandle> meshes;
    std::vector<motor::EntityID> entities;
    double generationMs = 0.0;
    double uploadMs = 0.0;
};

TerrainScene loadTerrain(motor::Renderer3D& renderer,
                         const motor::Heightfield& field,
                         motor::ECS<>& world)
{
    TerrainScene scene;
    const auto generationStart = Clock::now();
    auto chunks = motor::makeHeightfieldChunks(field, chunkSide);
    scene.generationMs = std::chrono::duration<double, std::milli>(
        Clock::now() - generationStart).count();
    if (chunks.size() != expectedChunks)
        throw std::runtime_error("1 km Heightfield did not generate 100 chunks");

    scene.meshes.reserve(chunks.size());
    scene.entities.reserve(chunks.size());
    const auto uploadStart = Clock::now();
    try
    {
        for (std::size_t i = 0; i < chunks.size(); ++i)
        {
            auto& chunk = chunks[i];
            const std::size_t startColumn = (i % 10) * chunkSide;
            const std::size_t startRow = (i / 10) * chunkSide;
            for (std::size_t row = 0; row <= chunkSide; ++row)
                for (std::size_t column = 0; column <= chunkSide; ++column)
                    chunk.geometry.vertices[row * (chunkSide + 1) + column].color =
                        terrainColor(field, startColumn + column, startRow + row);

            const auto mesh = renderer.createMesh(chunk.geometry);
            scene.meshes.push_back(mesh);
            const auto entity = world.addEntity();
            motor::CTransform3D transform;
            transform.position = chunk.placement;
            world.addComponent<motor::CTransform3D>(entity, transform);
            world.addComponent<motor::CMesh>(entity, mesh);
            world.addComponent<motor::CBounds3D>(
                entity, motor::CBounds3D{chunk.bounds.minimum, chunk.bounds.maximum});
            scene.entities.push_back(entity);
            motor::Geometry3D{}.vertices.swap(chunk.geometry.vertices);
            motor::Geometry3D{}.indices.swap(chunk.geometry.indices);
        }
    }
    catch (...)
    {
        for (auto entity : scene.entities)
            world.removeEntity(entity);
        for (auto mesh : scene.meshes)
            renderer.releaseMesh(mesh);
        throw;
    }
    scene.uploadMs = std::chrono::duration<double, std::milli>(
        Clock::now() - uploadStart).count();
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

void shutdownGame(motor::Renderer3D& renderer, motor::ECS<>& terrain,
                  TerrainScene& terrainScene)
{
    if (!terrainScene.meshes.empty() || !terrainScene.entities.empty())
        unloadTerrain(renderer, terrain, terrainScene);
    // Box and plane handles are renderer-owned protected primitives. Their
    // resources are reclaimed by Renderer3D destruction with the GL context.
}

void drawScene(motor::Engine& game, motor::ECS<>& playground,
               motor::ECS<>& terrain, example3d::SpectatorControls& spectator,
               bool inTerrain, bool culling)
{
    auto& renderer = game.renderer3D();
    auto camera = spectator.camera();
    if (inTerrain)
        camera.setPerspective(60.0f, 0.1f, terrainFarPlane);
    renderer.beginPass();
    renderer.setCamera(camera);
    if (inTerrain && culling)
    {
        const auto size = game.window().pixelSize();
        const motor::ViewFrustum3D frustum(camera, size.w, size.h);
        motor::submitWorld3D(terrain, renderer, frustum);
    }
    else
        motor::submitWorld3D(inTerrain ? terrain : playground, renderer);
    renderer.endPass();
}

bool runSmoke(motor::Engine& game, motor::Renderer3D& renderer,
              motor::ECS<>& playground, motor::ECS<>& terrain,
              example3d::SpectatorControls& spectator,
              const motor::Heightfield& field)
{
    for (int cycle = 0; cycle < 2; ++cycle)
    {
        auto scene = loadTerrain(renderer, field, terrain);
        if (scene.entities.size() != expectedChunks ||
            terrain.ViewEntities<motor::CMesh, motor::CTransform3D>().size() != expectedChunks)
            throw std::runtime_error("Terrain Scene must have one entity per chunk");
        spectator.setPosition({500.0f, 90.0f, 530.0f});
        game.beginFrame({91, 174, 218, 255});
        drawScene(game, playground, terrain, spectator, true, false);
        const auto stats = renderer.stats();
        if (stats.drawCalls != expectedChunks || stats.triangles != expectedTriangles)
            throw std::runtime_error("OpenGL terrain draw totals did not match 100/2,000,000");
        game.endFrame();

        spectator.setPosition({500.0f, 90.0f, 500.0f});
        game.beginFrame({91, 174, 218, 255});
        drawScene(game, playground, terrain, spectator, true, true);
        const auto culled = renderer.stats();
        if (culled.drawCalls == 0 || culled.drawCalls >= expectedChunks)
            throw std::runtime_error("Terrain frustum smoke did not filter off-screen chunks");
        game.endFrame();

        unloadTerrain(renderer, terrain, scene);
        if (!terrain.ViewEntities<motor::CMesh, motor::CTransform3D>().empty())
            throw std::runtime_error("Terrain Scene entities survived a switch to playground");
        game.beginFrame({91, 174, 218, 255});
        drawScene(game, playground, terrain, spectator, false, false);
        if (renderer.stats().drawCalls != 11)
            throw std::runtime_error("Playground did not restore its 11 drawables");
        game.endFrame();
    }
    auto activeScene = loadTerrain(renderer, field, terrain);
    shutdownGame(renderer, terrain, activeScene);
    std::cout << "GL smoke passed: 2 terrain draw cycles, 100 draws and 2,000,000 "
                 "triangles each, 2 culled views, 2 playground returns and active "
                 "terrain shutdown.\n";
    return true;
}
} // namespace

int main(int argc, char** argv)
{
    const bool smoke = argc > 1 && std::string(argv[1]) == "--smoke";
    const bool disableFont = argc > 2 && std::string(argv[2]) == "--no-font";
    motor::EngineConfig config;
    config.title = "motor minimal 3D Game | Playground";
    config.width = 960;
    config.height = 600;
    config.framerate = smoke ? 0 : config.framerate;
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
    const motor::Heightfield landscape = makeLandscape();

    example3d::SpectatorControls spectator;
    TerrainScene terrainScene;
    bool inTerrain = false;
    bool culling = false;
    const auto enterTerrain = [&] {
        if (inTerrain)
            return;
        terrainScene = loadTerrain(renderer, landscape, terrain);
        inTerrain = true;
        spectator.setPosition({500.0f, 90.0f, 530.0f});
        game.window().setWindowTitle("motor minimal 3D Game | Terrain");
    };
    const auto enterPlayground = [&] {
        if (!inTerrain)
            return;
        unloadTerrain(renderer, terrain, terrainScene);
        inTerrain = false;
        spectator.setPosition({0.0f, 1.5f, 1.0f});
        game.window().setWindowTitle("motor minimal 3D Game | Playground");
    };
    if (smoke)
    {
        runSmoke(game, renderer, playground, terrain, spectator, landscape);
        shutdownGame(renderer, terrain, terrainScene);
        return 0;
    }

    float fpsElapsed = 0.0f;
    int fpsFrames = 0;
    int gameFps = 0;
    bool running = true;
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
                if (inTerrain) enterPlayground(); else enterTerrain();
                continue;
            }
            if (event->type == motor::InputEvent::Type::Press &&
                event->code == motor::InputCode::C)
            {
                culling = !culling;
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
        drawScene(game, playground, terrain, spectator, inTerrain, culling);
        const auto stats = renderer.stats();
        const auto visible = static_cast<std::size_t>(stats.drawCalls);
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
        if (hasHudFont)
        {
            auto& hud = game.renderer();
            hud.fillRect({12.0f, 12.0f, 640.0f, 156.0f}, {0, 0, 0, 190});
            hud.drawText({"Click: capture mouse | T: switch Scene | C: culling",
                          hudFontName, {20.0f, 18.0f, 610.0f, 22.0f},
                          {255, 255, 255, 255}});
            hud.drawText({"W/S: forward/back    A/D: strafe", hudFontName,
                          {20.0f, 48.0f, 420.0f, 22.0f}, {255, 255, 255, 255}});
            hud.drawText({"Space/Shift: rise/descend    Mouse: look    Esc: release",
                          hudFontName, {20.0f, 78.0f, 610.0f, 22.0f},
                          {255, 255, 255, 255}});
            hud.drawText({inTerrain ? "Terrain: 10 m/s | hold Ctrl: 50 m/s | far plane 2,000 m"
                                    : "Playground flight: 5 m/s",
                          hudFontName, {20.0f, 108.0f, 610.0f, 22.0f},
                          {255, 255, 255, 255}});
            hud.drawText({statsLine, hudFontName, {20.0f, 138.0f, 620.0f, 22.0f},
                          {255, 255, 255, 255}});
            game.endFrame([&hud, hudFontName, &gameFps](int) {
                hud.drawText({"FPS: " + std::to_string(gameFps), hudFontName,
                              {550.0f, 18.0f, 85.0f, 22.0f},
                              {255, 255, 255, 255}});
            });
        }
        else
        {
            game.window().setWindowTitle("motor minimal 3D Game | " + statsLine +
                                         " | " + std::to_string(gameFps) + " FPS");
            game.endFrame();
        }
    }
    shutdownGame(renderer, terrain, terrainScene);
    return 0;
}
