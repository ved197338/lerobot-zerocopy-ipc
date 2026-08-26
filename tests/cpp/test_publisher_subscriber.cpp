#include "lerobot/ipc/publisher.hpp"
#include "lerobot/ipc/subscriber.hpp"
#include <cassert>
#include <iostream>

using namespace lerobot::ipc;

void test_pub_sub_pipeline() {
    std::string ch = "/test_pub_sub_ch";
    Publisher pub(ch, 4, OverwritePolicy::OVERWRITE_OLDEST);
    Subscriber sub(ch, 1000);

    FrameMetadata meta{};
    meta.width = 1920;
    meta.height = 1080;
    meta.channels = 3;

    uint8_t* wptr = pub.GetAvailableWritePtr(meta);
    assert(wptr != nullptr);
    wptr[0] = 0xAB;
    wptr[1] = 0xCD;
    pub.CommitWrite(1920 * 1080 * 3, 123456789ULL);

    FrameMetadata rmeta{};
    const uint8_t* rptr = sub.AcquireReadPtr(rmeta, 1000);
    assert(rptr != nullptr);
    assert(rmeta.width == 1920);
    assert(rmeta.height == 1080);
    assert(rmeta.timestamp_ns == 123456789ULL);
    assert(rptr[0] == 0xAB);
    assert(rptr[1] == 0xCD);

    sub.ReleaseReadPtr();
    std::cout << "[PASS] test_pub_sub_pipeline\n";
}

int main() {
    try {
        test_pub_sub_pipeline();
        std::cout << "All publisher_subscriber C++ tests passed!\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "Test failed: " << e.what() << "\n";
        return 1;
    }
}
