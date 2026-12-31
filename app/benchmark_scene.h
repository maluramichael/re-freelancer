#pragma once

#include <string_view>

namespace fl {

class FrontEnd;

inline constexpr int kBenchmarkSeed = 8892;
inline constexpr int kBenchmarkWarmup = 30;

enum class BenchmarkScene { City, Bar, Story, Flight, Fight };

BenchmarkScene benchmark_scene(std::string_view name);
int benchmark_frames(BenchmarkScene scene);
double benchmark_step(BenchmarkScene scene);
void prepare_benchmark(FrontEnd& front, BenchmarkScene scene);
void check_benchmark(FrontEnd& front, BenchmarkScene scene);

}  // namespace fl
