#include "Spectator.hpp"
#include "TerrainBenchmark.hpp"

#include <SDL3/SDL.h>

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
            field.elevations[row * side + column] =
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

std::size_t drawScene(motor::Engine& game, motor::ECS<>& world,
                      example3d::SpectatorControls& spectator,
                      SceneMode mode, bool culling)
{
    auto& renderer = game.renderer3D();
    auto camera = spectator.camera();
    const bool inTerrain = mode == SceneMode::Terrain;
    if (inTerrain)
        camera.setPerspective(60.0f, 0.1f, terrainFarPlane);
    renderer.beginPass();
    renderer.setCamera(camera);
    std::size_t visibleChunks = 0;
    if (inTerrain && culling)
    {
        const auto size = game.window().pixelSize();
        const motor::ViewFrustum3D frustum(camera, size.w, size.h);
        motor::submitWorld3D(world, renderer, frustum);
        visibleChunks = static_cast<std::size_t>(renderer.stats().drawCalls);
    }
    else
    {
        if (inTerrain)
        {
            const auto size = game.window().pixelSize();
            const motor::ViewFrustum3D frustum(camera, size.w, size.h);
            for (const auto entity : world.ViewEntities<motor::CBounds3D,
                                                         motor::CTransform3D, motor::CMesh>())
            {
                const auto& bounds = world.getComponent<motor::CBounds3D>(entity);
                const auto& transform = world.getComponent<motor::CTransform3D>(entity);
                if (frustum.intersects({bounds.minimum, bounds.maximum}, transform))
                    ++visibleChunks;
            }
        }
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
        spectator.setPosition({500.0f, 90.0f, 530.0f});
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
                   int gameFps, bool inTerrain)
{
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
                                     " | " + std::to_string(gameFps) + " FPS");
        game.endFrame();
    }
}

void runSmoke(motor::Engine& game, motor::Renderer3D& renderer,
              motor::ECS<>& playground, motor::ECS<>& terrain,
              example3d::SpectatorControls& spectator,
              const motor::Heightfield& field, bool hasHudFont,
              const std::string& hudFontName)
{
    bool inTerrain = false;
    TerrainScene scene;
    for (int cycle = 0; cycle < 2; ++cycle)
    {
        switchScene(renderer, terrain, scene, inTerrain, spectator, field, true,
                    game.window());
        if (scene.entities.size() != expectedChunks ||
            terrain.ViewEntities<motor::CMesh, motor::CTransform3D>().size() != expectedChunks)
            throw std::runtime_error("Terrain Scene must have one entity per chunk");
        spectator.setPosition({500.0f, 90.0f, 530.0f});
        game.beginFrame({91, 174, 218, 255});
        drawScene(game, terrain, spectator, SceneMode::Terrain, false);
        const auto stats = renderer.stats();
        if (stats.drawCalls != expectedChunks || stats.triangles != expectedTriangles)
            throw std::runtime_error("OpenGL terrain draw totals did not match 100/2,000,000");
        presentStatus(game, hasHudFont, hudFontName, "Terrain smoke | culling off", 0, true);

        spectator.setPosition({500.0f, 90.0f, 500.0f});
        game.beginFrame({91, 174, 218, 255});
        drawScene(game, terrain, spectator, SceneMode::Terrain, true);
        const auto culled = renderer.stats();
        if (culled.drawCalls == 0 || culled.drawCalls >= expectedChunks)
            throw std::runtime_error("Terrain frustum smoke did not filter off-screen chunks");
        presentStatus(game, hasHudFont, hudFontName, "Terrain smoke | culling on", 0, true);

        switchScene(renderer, terrain, scene, inTerrain, spectator, field, false,
                    game.window());
        if (!terrain.ViewEntities<motor::CMesh, motor::CTransform3D>().empty())
            throw std::runtime_error("Terrain Scene entities survived a switch to playground");
        game.beginFrame({91, 174, 218, 255});
        drawScene(game, playground, spectator, SceneMode::Playground, false);
        if (renderer.stats().drawCalls != 11)
            throw std::runtime_error("Playground did not restore its 11 drawables");
        presentStatus(game, hasHudFont, hudFontName, "Playground smoke", 0, false);
    }
    switchScene(renderer, terrain, scene, inTerrain, spectator, field, true,
                game.window());
    unloadTerrain(renderer, terrain, scene);
    std::cout << "GL smoke passed: 2 terrain draw cycles, 100 draws and 2,000,000 "
                 "triangles each, 2 culled views, 2 playground returns and active "
                 "terrain shutdown.\n";
}

int runBenchmark(motor::Engine& game, motor::Renderer3D& renderer,
                 motor::ECS<>& terrain, const motor::Heightfield& large,
                 double largeSampleGenerationMs)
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
            drawScene(game, terrain, spectator, SceneMode::Terrain, useCulling);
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
    bool inTerrain = false;
    bool culling = false;
    if (smoke)
    {
        runSmoke(game, renderer, playground, terrain, spectator, landscape,
                 hasHudFont, hudFontName);
        return 0;
    }
    if (benchmark)
    {
        const auto status = runBenchmark(game, renderer, terrain, landscape,
                                         landscapeGenerationMs);
        return status;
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
                switchScene(renderer, terrain, terrainScene, inTerrain, spectator,
                            landscape, !inTerrain, game.window());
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
        const auto visible = drawScene(game, inTerrain ? terrain : playground, spectator,
                                       inTerrain ? SceneMode::Terrain : SceneMode::Playground,
                                       culling);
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
        presentStatus(game, hasHudFont, hudFontName, statsLine, gameFps, inTerrain);
    }
    unloadTerrain(renderer, terrain, terrainScene);
    return 0;
}
