#include "lerobot/ipc/publisher.hpp"
#include "lerobot/ipc/subscriber.hpp"
#include <iostream>
#include <chrono>
#include <thread>
#include <vector>
#include <numeric>
#include <algorithm>

using namespace lerobot::ipc;

void run_throughput_benchmark(uint32_t width, uint32_t height, int num_frames) {
    std::string ch = "/bench_ipc_channel";
    size_t payload_bytes = static_cast<size_t>(width) * height * 3;

    std::cout << "Starting benchmark for " << width << "x" << height << " (" 
              << (payload_bytes / (1024.0 * 1024.0)) << " MB/frame), Total frames: " << num_frames << "\n";

    std::vector<double> latencies_us;
    latencies_us.reserve(num_frames);

    Publisher pub(ch, 8, OverwritePolicy::OVERWRITE_OLDEST);

    std::thread sub_thread([&]() {
        Subscriber sub(ch, 5000);
        for (int i = 0; i < num_frames; ++i) {
            FrameMetadata meta;
            const uint8_t* ptr = sub.AcquireReadPtr(meta, 100);
            if (ptr) {
                auto now_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(
                    std::chrono::high_resolution_clock::now().time_since_epoch()).count();
                if (now_ns > meta.timestamp_ns) {
                    latencies_us.push_back(static_cast<double>(now_ns - meta.timestamp_ns) / 1000.0);
                }
                sub.ReleaseReadPtr();
            }
        }
    });

    std::thread pub_thread([&]() {
        for (int i = 0; i < num_frames; ++i) {
            FrameMetadata meta{};
            meta.width = width;
            meta.height = height;
            meta.channels = 3;

            uint8_t* ptr = pub.GetAvailableWritePtr(meta, 5000);
            if (ptr) {
                ptr[0] = static_cast<uint8_t>(i % 256);
                auto ts = std::chrono::duration_cast<std::chrono::nanoseconds>(
                    std::chrono::high_resolution_clock::now().time_since_epoch()).count();
                pub.CommitWrite(payload_bytes, static_cast<uint64_t>(ts));
            }
        }
    });

    pub_thread.join();
    sub_thread.join();

    if (!latencies_us.empty()) {
        double sum = std::accumulate(latencies_us.begin(), latencies_us.end(), 0.0);
        double avg_lat = sum / latencies_us.size();
        std::sort(latencies_us.begin(), latencies_us.end());
        double p99_lat = latencies_us[static_cast<size_t>(latencies_us.size() * 0.99)];

        std::cout << "Results for " << width << "x" << height << ":\n"
                  << "  Average Latency: " << avg_lat << " us\n"
                  << "  P99 Latency:     " << p99_lat << " us\n"
                  << "  Total Latency samples: " << latencies_us.size() << "\n\n";
    }
}

int main() {
    try {
        run_throughput_benchmark(1920, 1080, 1000);
        run_throughput_benchmark(3840, 2160, 500); // 4K resolution
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "Benchmark failed: " << e.what() << "\n";
        return 1;
    }
}
