#pragma once

#include <atomic>
#include <chrono>
#include <mutex>
#include <string>
#include <utility>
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

// The benchmark owns one trace per process and joins the landing loader before reading or destroying it.
class LoadTrace {
public:
    LoadTrace() { active.store(this); }
    ~LoadTrace() { active.store(nullptr); }
    LoadTrace(const LoadTrace&) = delete;
    LoadTrace& operator=(const LoadTrace&) = delete;
    LoadTrace(LoadTrace&&) = delete;
    LoadTrace& operator=(LoadTrace&&) = delete;

    std::vector<LoadSample> finish() {
        active.store(nullptr);
        return std::move(samples_);
    }

private:
    friend class LoadTimer;
    std::vector<LoadSample> samples_;
    std::mutex mutex_;
    inline static std::atomic<LoadTrace*> active{nullptr};
};

class LoadTimer {
public:
    LoadTimer(const char* kind, const std::string& name) : trace_(LoadTrace::active.load()) {
        if (!trace_) return;
        const std::lock_guard<std::mutex> guard(trace_->mutex_);
        index_ = trace_->samples_.size();
        trace_->samples_.push_back({kind, name});
        start_ = BenchmarkClock::now();
    }
    ~LoadTimer() {
        if (!trace_) return;
        const double ms = elapsed_ms(start_, BenchmarkClock::now());
        const std::lock_guard<std::mutex> guard(trace_->mutex_);
        trace_->samples_[index_].ms = ms;
    }
    LoadTimer(const LoadTimer&) = delete;
    LoadTimer& operator=(const LoadTimer&) = delete;
    LoadTimer(LoadTimer&&) = delete;
    LoadTimer& operator=(LoadTimer&&) = delete;

private:
    LoadTrace* trace_;
    size_t index_ = 0;
    BenchmarkClock::time_point start_;
};

}  // namespace fl
