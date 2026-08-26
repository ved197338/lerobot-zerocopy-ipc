#include "lerobot/ipc/stats.hpp"

namespace lerobot::ipc {

PerformanceTracker::PerformanceTracker()
    : start_time_(std::chrono::high_resolution_clock::now()) {}

void PerformanceTracker::record_publish(size_t payload_bytes, uint64_t latency_ns) {
    published_count_.fetch_add(1, std::memory_order_relaxed);
    total_bytes_.fetch_add(payload_bytes, std::memory_order_relaxed);
    if (latency_ns > 0) {
        total_latency_ns_.fetch_add(latency_ns, std::memory_order_relaxed);
    }
}

void PerformanceTracker::record_read(size_t payload_bytes, uint64_t latency_ns) {
    read_count_.fetch_add(1, std::memory_order_relaxed);
    if (latency_ns > 0) {
        total_latency_ns_.fetch_add(latency_ns, std::memory_order_relaxed);
    }
}

void PerformanceTracker::record_drop(uint64_t count) {
    dropped_count_.fetch_add(count, std::memory_order_relaxed);
}

StreamMetrics PerformanceTracker::snapshot() {
    auto now = std::chrono::high_resolution_clock::now();
    double duration_sec = std::chrono::duration<double>(now - start_time_).count();

    StreamMetrics metrics;
    metrics.total_frames_published = published_count_.load(std::memory_order_relaxed);
    metrics.total_frames_read = read_count_.load(std::memory_order_relaxed);
    metrics.total_frames_dropped = dropped_count_.load(std::memory_order_relaxed);
    metrics.total_bytes_transferred = total_bytes_.load(std::memory_order_relaxed);

    if (duration_sec > 0.0) {
        metrics.fps = static_cast<double>(metrics.total_frames_published) / duration_sec;
        metrics.bandwidth_mbps = (static_cast<double>(metrics.total_bytes_transferred) / (1024.0 * 1024.0)) / duration_sec;
    }

    if (metrics.total_frames_published > 0) {
        metrics.avg_latency_us = (static_cast<double>(total_latency_ns_.load(std::memory_order_relaxed)) / 1000.0) / static_cast<double>(metrics.total_frames_published);
    }

    return metrics;
}

void PerformanceTracker::reset() {
    published_count_.store(0, std::memory_order_relaxed);
    read_count_.store(0, std::memory_order_relaxed);
    dropped_count_.store(0, std::memory_order_relaxed);
    total_bytes_.store(0, std::memory_order_relaxed);
    total_latency_ns_.store(0, std::memory_order_relaxed);
    start_time_ = std::chrono::high_resolution_clock::now();
}

} // namespace lerobot::ipc
