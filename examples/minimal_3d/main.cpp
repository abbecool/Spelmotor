#include "Spectator.hpp"

#include <glad/glad.h>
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
#include <numeric>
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
    const auto uploadStart = Clock::now();
    try
    {
        for (auto& chunk : chunks)
        {
            const auto startColumn = static_cast<std::size_t>(chunk.placement.x / field.spacing);
            const auto startRow = static_cast<std::size_t>(chunk.placement.z / field.spacing);
            const auto columns = static_cast<std::size_t>(
                std::lround((chunk.bounds.maximum.x - chunk.bounds.minimum.x) / field.spacing)) + 1;
            const auto rows = static_cast<std::size_t>(
                std::lround((chunk.bounds.maximum.z - chunk.bounds.minimum.z) / field.spacing)) + 1;
            for (std::size_t row = 0; row < rows; ++row)
                for (std::size_t column = 0; column < columns; ++column)
                    chunk.geometry.vertices[row * columns + column].color =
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

struct BenchmarkResult
{
    std::vector<double> frameTimesMs;
    std::uint64_t totalDrawCalls = 0;
    std::uint64_t totalIndices = 0;
    std::uint64_t totalTriangles = 0;
};

motor::Vec3 flightPosition(motor::Vec3 center, float radius, int frame)
{
    const float phase = static_cast<float>(frame % 240) *
                        (2.0f * 3.14159265358979323846f / 240.0f);
    return {center.x + std::sin(phase) * radius,
            center.y + std::sin(phase * 2.0f) * radius * 0.12f,
            center.z + (std::cos(phase) - 1.0f) * radius * 0.35f};
}

BenchmarkResult runBenchmarkMode(motor::Engine& game, motor::ECS<>& world,
                                 example3d::SpectatorControls& spectator,
                                 motor::Vec3 center, float radius, bool culling)
{
    constexpr int warmupFrames = 30;
    constexpr int measuredFrames = 240;
    BenchmarkResult result;
    result.frameTimesMs.reserve(measuredFrames);
    auto& renderer = game.renderer3D();
    for (int i = 0; i < warmupFrames + measuredFrames; ++i)
    {
        spectator.setPosition(flightPosition(center, radius, i));
        const auto start = Clock::now();
        game.beginFrame({91, 174, 218, 255});
        drawScene(game, world, world, spectator, true, culling);
        const auto stats = renderer.stats();
        if (i >= warmupFrames)
        {
            result.totalDrawCalls += stats.drawCalls;
            result.totalIndices += stats.submittedIndices;
            result.totalTriangles += stats.triangles;
        }
        game.endFrame();
        if (i >= warmupFrames)
            result.frameTimesMs.push_back(std::chrono::duration<double, std::milli>(
                Clock::now() - start).count());
    }
    return result;
}

std::vector<unsigned char> renderPose(motor::Engine& game, motor::ECS<>& world,
                                      example3d::SpectatorControls& spectator,
                                      motor::Vec3 position, bool culling)
{
    spectator.setPosition(position);
    game.beginFrame({91, 174, 218, 255});
    drawScene(game, world, world, spectator, true, culling);
    glFinish();
    const auto size = game.window().pixelSize();
    std::vector<unsigned char> pixels(static_cast<std::size_t>(size.w) * size.h * 4);
    glReadBuffer(GL_BACK);
    glReadPixels(0, 0, size.w, size.h, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
    game.endFrame();
    return pixels;
}

bool containsTerrainPixel(const std::vector<unsigned char>& pixels)
{
    for (std::size_t i = 0; i + 3 < pixels.size(); i += 4)
        if (pixels[i] != 91 || pixels[i + 1] != 174 || pixels[i + 2] != 218 ||
            pixels[i + 3] != 255)
            return true;
    return false;
}

void printBenchmarkResult(const char* label, const BenchmarkResult& result,
                          std::size_t loadedChunks)
{
    auto times = result.frameTimesMs;
    std::sort(times.begin(), times.end());
    const double averageMs = std::accumulate(times.begin(), times.end(), 0.0) /
                             static_cast<double>(times.size());
    const auto p99Index = std::min(times.size() - 1,
                                   static_cast<std::size_t>(std::ceil(times.size() * 0.99)) - 1);
    const double lowMs = times[p99Index];
    std::cout << label << ": avgFPS=" << 1000.0 / averageMs
              << " 1%lowFPS=" << 1000.0 / lowMs
              << " avgFrameMs=" << averageMs << " worstFrameMs=" << times.back()
              << " chunks=" << loadedChunks
              << " avgSubmitted=" << static_cast<double>(result.totalDrawCalls) / times.size()
              << " avgIndices=" << static_cast<double>(result.totalIndices) / times.size()
              << " avgTriangles=" << static_cast<double>(result.totalTriangles) / times.size()
              << '\n';
}

int runBenchmark(motor::Engine& game, motor::Renderer3D& renderer,
                 motor::ECS<>& terrain, const motor::Heightfield& small,
                 const motor::Heightfield& large)
{
    const auto size = game.window().pixelSize();
    if (size.w != 1920 || size.h != 1080)
        throw std::runtime_error("benchmark requires a 1920x1080 drawable; got " +
                                 std::to_string(size.w) + "x" + std::to_string(size.h));
    if (!SDL_GL_SetSwapInterval(0))
        throw std::runtime_error(std::string("could not disable OpenGL vsync: ") + SDL_GetError());

    const auto runArea = [&](const char* name, const motor::Heightfield& field,
                             std::size_t cellsPerChunk, motor::Vec3 position) {
        auto scene = loadTerrain(renderer, field, terrain, cellsPerChunk);
        std::cout << name << " setup: side=" << field.columns << " samples, "
                  << scene.entities.size() << " chunks, generationMs="
                  << scene.generationMs << " uploadMs=" << scene.uploadMs << '\n';
        example3d::SpectatorControls spectator;
        const float radius = field.columns == 101 ? 20.0f : 200.0f;
        const auto unfiltered = runBenchmarkMode(game, terrain, spectator, position,
                                                 radius, false);
        const auto filtered = runBenchmarkMode(game, terrain, spectator, position,
                                               radius, true);
        if (scene.entities.size() > 1 &&
            filtered.totalDrawCalls >= unfiltered.totalDrawCalls)
            throw std::runtime_error(std::string(name) +
                                     " filtering did not reduce terrain submissions");
        constexpr int checkedPoses[] = {0, 60, 120, 180};
        for (const int pose : checkedPoses)
        {
            const auto positionAtPose = flightPosition(position, radius, pose);
            const auto plainPixels = renderPose(game, terrain, spectator,
                                                positionAtPose, false);
            const auto culledPixels = renderPose(game, terrain, spectator,
                                                 positionAtPose, true);
            if (!containsTerrainPixel(plainPixels))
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
        printBenchmarkResult("  unfiltered", unfiltered, scene.entities.size());
        printBenchmarkResult("  filtered", filtered, scene.entities.size());
        unloadTerrain(renderer, terrain, scene);
    };

    std::cout << "GL benchmark: uncapped, vsync off, 1920x1080, 30 warmup + "
                 "240 measured frames per mode.\n";
    runArea("100m square", small, 100, {50.0f, 30.0f, 80.0f});
    runArea("1km square", large, 100, {500.0f, 90.0f, 800.0f});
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
    if (benchmark)
    {
        const auto small = makeLandscape(101);
        const auto status = runBenchmark(game, renderer, terrain, small, landscape);
        shutdownGame(renderer, terrain, terrainScene);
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
