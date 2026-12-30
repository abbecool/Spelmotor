#pragma once

#include "Spectator.hpp"

#include <motor/Engine.hpp>

#include <cstdint>
#include <cstddef>
#include <functional>
#include <vector>

namespace example3d
{
struct BenchmarkResult
{
    std::vector<double> frameTimesMs;
    std::uint64_t totalDrawCalls = 0;
    std::uint64_t totalIndices = 0;
    std::uint64_t totalTriangles = 0;
};

using BenchmarkDraw = std::function<void(bool culling)>;

motor::Vec3 flightPosition(motor::Vec3 center, float radius, int frame);
BenchmarkResult runBenchmarkMode(motor::Engine& game,
                                 SpectatorControls& spectator,
                                 motor::Vec3 center, float radius,
                                 bool culling, const BenchmarkDraw& draw);
std::vector<unsigned char> renderPose(motor::Engine& game,
                                      SpectatorControls& spectator,
                                      motor::Vec3 position, bool culling,
                                      const BenchmarkDraw& draw);
bool containsTerrainPixel(const std::vector<unsigned char>& pixels);
void printBenchmarkResult(const char* label, const BenchmarkResult& result,
                          std::size_t loadedChunks);
}
