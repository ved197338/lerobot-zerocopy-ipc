#pragma once

#include <cstdint>
#include <atomic>
#include <chrono>
#include <string>

namespace lerobot::ipc {

struct StreamMetrics {
    uint64_t total_frames_published{0};
    uint64_t total_frames_read{0};
    uint64_t total_frames_dropped{0};
    double fps{0.0};
    double bandwidth_mbps{0.0};
    double avg_latency_us{0.0};
    double p99_latency_us{0.0};
    uint64_t total_bytes_transferred{0};
};

class PerformanceTracker {
public:
    PerformanceTracker();

    void record_publish(size_t payload_bytes, uint64_t latency_ns = 0);
    void record_read(size_t payload_bytes, uint64_t latency_ns = 0);
    void record_drop(uint64_t count = 1);

    StreamMetrics snapshot();
    void reset();

private:
    std::atomic<uint64_t> published_count_{0};
    std::atomic<uint64_t> read_count_{0};
    std::atomic<uint64_t> dropped_count_{0};
    std::atomic<uint64_t> total_bytes_{0};
    std::atomic<uint64_t> total_latency_ns_{0};

    std::chrono::high_resolution_clock::time_point start_time_;
};

} // namespace lerobot::ipc
