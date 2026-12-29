#include <motor/Engine.hpp>

#include <chrono>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <thread>

namespace
{
void require(bool condition, const char* message)
{
    if (!condition)
    {
        throw std::runtime_error(message);
    }
}
}

int main()
{
    using namespace std::chrono;
    try
    {
        motor::Engine engine({.title = "motor engine timing test",
                              .width = 64,
                              .height = 64,
                              .framerate = 25});

        const auto first = engine.deltaSeconds();
        require(std::isfinite(first) && first >= 0.0f,
                "first delta must be finite and nonnegative");

        engine.beginFrame();
        engine.endFrame();
        engine.beginFrame();
        const auto independentStart = steady_clock::now();
        engine.endFrame();
        engine.beginFrame();
        const auto independentElapsed =
            duration<float>(steady_clock::now() - independentStart).count();
        const auto measured = engine.deltaSeconds();
        require(std::abs(measured - independentElapsed) < 0.025f,
                "delta must track elapsed time between frame starts");
        engine.endFrame();

        for (int sample = 0; sample < 3; ++sample)
        {
            engine.beginFrame();
            const auto frameStart = steady_clock::now();
            engine.endFrame();
            engine.beginFrame();
            const auto actual = duration<float>(steady_clock::now() - frameStart).count();
            require(std::abs(engine.deltaSeconds() - actual) < 0.025f,
                    "capped delta must match an independent frame interval");
            engine.endFrame();
        }
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
