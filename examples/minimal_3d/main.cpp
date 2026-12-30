#include "Spectator.hpp"

#include <motor/ECS.hpp>
#include <motor/Engine.hpp>
#include <motor/RenderDriver.hpp>
#include <motor/render3d/WorldSubmission3D.hpp>

#include <filesystem>
#include <iostream>
#include <string>

int main(int argc, char** argv)
{
    motor::EngineConfig config;
    config.title = "motor minimal 3D Game";
    config.width = 960;
    config.height = 600;
    config.driver = motor::RenderDriver::OpenGL;
    motor::Engine game(config);

    motor::ECS<> world;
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
    const bool hasHudFont = std::filesystem::exists(hudFontPath);
    if (hasHudFont)
    {
        game.renderer().loadFont(hudFontName, hudFontPath.string(), 20);
    }
    else
    {
        std::cerr << "HUD font not found: assets/Minecraft.ttf (beside the "
                     "working directory or executable). Copy Heaven-Hell's "
                     "Minecraft.ttf there to enable the "
                     "controls and FPS overlay. Flight controls remain active.\n";
    }

    const auto box = renderer.createBox();
    const auto plane = renderer.createPlane();
    example3d::populateWorld(world, box, plane);

    example3d::SpectatorControls spectator;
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
        spectator.update(game.deltaSeconds());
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
        renderer.beginPass();
        renderer.setCamera(spectator.camera());
        motor::submitWorld3D(world, renderer);
        renderer.endPass();
        if (hasHudFont)
        {
            auto& hud = game.renderer();
            hud.fillRect({12.0f, 12.0f, 510.0f, 126.0f}, {0, 0, 0, 190});
            hud.drawText({"Click: capture mouse", hudFontName,
                          {20.0f, 18.0f, 300.0f, 22.0f},
                          {255, 255, 255, 255}});
            hud.drawText({"W/S: forward/back    A/D: strafe", hudFontName,
                          {20.0f, 48.0f, 420.0f, 22.0f},
                          {255, 255, 255, 255}});
            hud.drawText({"Space/Shift: rise/descend    Mouse: look    Esc: release",
                          hudFontName, {20.0f, 78.0f, 492.0f, 22.0f},
                          {255, 255, 255, 255}});
            game.endFrame([&hud, hudFontName, &gameFps](int) {
                hud.drawText({"FPS: " + std::to_string(gameFps), hudFontName,
                              {20.0f, 108.0f, 120.0f, 22.0f},
                              {255, 255, 255, 255}});
            });
        }
        else
        {
            game.endFrame();
        }
    }
    return 0;
}
