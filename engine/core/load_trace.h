#pragma once
#include <chrono>
#include <string>
#include <vector>

namespace fl {

using BenchmarkClock = std::chrono::steady_clock;

inline double elapsed_ms(BenchmarkClock::time_point from, BenchmarkClock::time_point to) {
    return std::chrono::duration<double, std::milli>(to - from).count();
}

struct LoadSample {
    const char* kind;
    std::string name;
    double ms = 0;
};

class LoadTrace {
public:
    LoadTrace() { active = &samples; }
    ~LoadTrace() { active = nullptr; }
    LoadTrace(const LoadTrace&) = delete;
    LoadTrace& operator=(const LoadTrace&) = delete;
    LoadTrace(LoadTrace&&) = delete;
    LoadTrace& operator=(LoadTrace&&) = delete;

    std::vector<LoadSample> samples;

private:
    friend class LoadTimer;
    inline static thread_local std::vector<LoadSample>* active = nullptr;
};

class LoadTimer {
public:
    LoadTimer(const char* kind, const std::string& name) : samples_(LoadTrace::active) {
        if (!samples_) return;
        index_ = samples_->size();
        samples_->push_back({kind, name});
        start_ = BenchmarkClock::now();
    }
    ~LoadTimer() {
        if (samples_) (*samples_)[index_].ms = elapsed_ms(start_, BenchmarkClock::now());
    }
    LoadTimer(const LoadTimer&) = delete;
    LoadTimer& operator=(const LoadTimer&) = delete;
    LoadTimer(LoadTimer&&) = delete;
    LoadTimer& operator=(LoadTimer&&) = delete;

private:
    std::vector<LoadSample>* samples_;
    size_t index_ = 0;
    BenchmarkClock::time_point start_;
};

}  // namespace fl
