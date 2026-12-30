#include "TerrainBenchmark.hpp"

#include <glad/glad.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <iostream>
#include <numeric>

namespace example3d
{
motor::Vec3 flightPosition(motor::Vec3 center, float radius, int frame)
{
    const float phase = static_cast<float>(frame % 240) *
                        (2.0f * 3.14159265358979323846f / 240.0f);
    return {center.x + std::sin(phase) * radius,
            center.y + std::sin(phase * 2.0f) * radius * 0.12f,
            center.z + (std::cos(phase) - 1.0f) * radius * 0.35f};
}

BenchmarkResult runBenchmarkMode(motor::Engine& game,
                                 SpectatorControls& spectator,
                                 motor::Vec3 center, float radius,
                                 bool culling, const BenchmarkDraw& draw)
{
    constexpr int warmupFrames = 30;
    constexpr int measuredFrames = 240;
    BenchmarkResult result;
    result.frameTimesMs.reserve(measuredFrames);
    auto& renderer = game.renderer3D();
    for (int i = 0; i < warmupFrames + measuredFrames; ++i)
    {
        spectator.setPosition(flightPosition(center, radius, i));
        const auto start = std::chrono::steady_clock::now();
        game.beginFrame({91, 174, 218, 255});
        draw(culling);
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
                std::chrono::steady_clock::now() - start).count());
    }
    return result;
}

std::vector<unsigned char> renderPose(motor::Engine& game,
                                      SpectatorControls& spectator,
                                      motor::Vec3 position, bool culling,
                                      const BenchmarkDraw& draw)
{
    spectator.setPosition(position);
    game.beginFrame({91, 174, 218, 255});
    draw(culling);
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
}
