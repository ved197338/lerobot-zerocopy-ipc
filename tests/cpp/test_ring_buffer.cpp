#include "lerobot/ipc/memory_map.hpp"
#include "lerobot/ipc/ring_buffer.hpp"
#include <cassert>
#include <iostream>
#include <cstring>

using namespace lerobot::ipc;

void test_ring_buffer_read_write() {
    std::string ch = "/test_ring_buffer_01";
    auto region = SharedMemoryManager::create_publisher_region(ch, 4, OverwritePolicy::OVERWRITE_OLDEST);
    LockFreeRingBuffer rb(region.get());

    FrameMetadata write_meta{};
    write_meta.width = 640;
    write_meta.height = 480;
    write_meta.channels = 3;
    write_meta.payload_bytes = 640 * 480 * 3;

    uint8_t* write_ptr = rb.acquire_write_slot(write_meta);
    assert(write_ptr != nullptr);

    const char* sample_data = "LE_ROBOT_ZERO_COPY_TEST";
    std::memcpy(write_ptr, sample_data, std::strlen(sample_data) + 1);

    rb.commit_write(write_meta.slot_index, write_meta);
    assert(rb.total_written() == 1);

    uint64_t local_idx = 0;
    FrameMetadata read_meta{};
    const uint8_t* read_ptr = rb.acquire_read_slot(local_idx, read_meta);
    assert(read_ptr != nullptr);
    assert(read_meta.width == 640);
    assert(read_meta.height == 480);
    assert(std::strcmp(reinterpret_cast<const char*>(read_ptr), sample_data) == 0);

    rb.release_read_slot(read_meta.slot_index);
    std::cout << "[PASS] test_ring_buffer_read_write\n";
}

int main() {
    try {
        test_ring_buffer_read_write();
        std::cout << "All ring_buffer C++ tests passed!\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "Test failed: " << e.what() << "\n";
        return 1;
    }
}
