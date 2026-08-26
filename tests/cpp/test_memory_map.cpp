#include "lerobot/ipc/memory_map.hpp"
#include "lerobot/ipc/logger.hpp"
#include <cassert>
#include <iostream>

using namespace lerobot::ipc;

void test_create_and_attach() {
    std::string ch = "/test_shm_channel_01";
    
    // Create publisher region
    auto pub_region = SharedMemoryManager::create_publisher_region(ch, 4, OverwritePolicy::OVERWRITE_OLDEST);
    assert(pub_region != nullptr);
    assert(pub_region->header()->num_slots == 4);
    assert(pub_region->header()->magic == LEROBOT_IPC_MAGIC);

    // Attach subscriber region
    auto sub_region = SharedMemoryManager::attach_subscriber_region(ch, 1000);
    assert(sub_region != nullptr);
    assert(sub_region->header()->num_slots == 4);
    assert(sub_region->header()->magic == LEROBOT_IPC_MAGIC);

    std::cout << "[PASS] test_create_and_attach\n";
}

void test_slot_pointers() {
    std::string ch = "/test_shm_channel_02";
    auto region = SharedMemoryManager::create_publisher_region(ch, 8, OverwritePolicy::OVERWRITE_OLDEST);
    
    for (uint32_t i = 0; i < 8; ++i) {
        SharedSlot* slot = region->slot(i);
        assert(slot != nullptr);
        assert(slot->metadata.slot_index == i);
    }

    assert(region->slot(8) == nullptr);
    std::cout << "[PASS] test_slot_pointers\n";
}

int main() {
    try {
        test_create_and_attach();
        test_slot_pointers();
        std::cout << "All memory_map C++ tests passed!\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "Test failed: " << e.what() << "\n";
        return 1;
    }
}
