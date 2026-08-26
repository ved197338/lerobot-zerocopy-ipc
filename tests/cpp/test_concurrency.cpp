#include "lerobot/ipc/publisher.hpp"
#include "lerobot/ipc/subscriber.hpp"
#include <iostream>
#include <thread>
#include <atomic>
#include <cassert>

using namespace lerobot::ipc;

void test_concurrent_pub_sub() {
    std::string ch = "/test_concurrency_ch";
    const int NUM_FRAMES = 500;
    std::atomic<int> read_count{0};

    Publisher pub(ch, 8, OverwritePolicy::OVERWRITE_OLDEST);

    std::thread pub_thread([&]() {
        for (int i = 0; i < NUM_FRAMES; ++i) {
            FrameMetadata meta{};
            meta.width = 100;
            meta.height = 100;
            meta.channels = 3;

            uint8_t* ptr = pub.GetAvailableWritePtr(meta, 500);
            if (ptr) {
                ptr[0] = static_cast<uint8_t>(i % 256);
                pub.CommitWrite(30000);
            }
            std::this_thread::sleep_for(std::chrono::microseconds(100));
        }
    });

    std::thread sub_thread([&]() {
        Subscriber sub(ch, 1000);
        for (int i = 0; i < NUM_FRAMES; ++i) {
            FrameMetadata meta{};
            const uint8_t* ptr = sub.AcquireReadPtr(meta, 50);
            if (ptr) {
                read_count.fetch_add(1);
                sub.ReleaseReadPtr();
            }
        }
    });

    pub_thread.join();
    sub_thread.join();

    std::cout << "[PASS] test_concurrent_pub_sub: Processed " << read_count.load() << " / " << NUM_FRAMES << " frames.\n";
    assert(read_count.load() > 0);
}

int main() {
    try {
        test_concurrent_pub_sub();
        std::cout << "All concurrency C++ tests passed!\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "Test failed: " << e.what() << "\n";
        return 1;
    }
}
