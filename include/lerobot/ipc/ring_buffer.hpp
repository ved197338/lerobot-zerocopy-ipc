#pragma once

#include "lerobot/ipc/types.hpp"
#include "lerobot/ipc/memory_map.hpp"
#include "lerobot/ipc/sync_primitive.hpp"
#include "lerobot/ipc/stats.hpp"

#include <atomic>
#include <cstdint>
#include <chrono>

namespace lerobot::ipc {

class LockFreeRingBuffer {
public:
    explicit LockFreeRingBuffer(MemoryMappedRegion* region);
    ~LockFreeRingBuffer() = default;

    LockFreeRingBuffer(const LockFreeRingBuffer&) = delete;
    LockFreeRingBuffer& operator=(const LockFreeRingBuffer&) = delete;

    uint8_t* acquire_write_slot(FrameMetadata& out_meta, uint32_t timeout_ms = 1000);
    void commit_write(uint32_t slot_index, const FrameMetadata& metadata);

    const uint8_t* acquire_read_slot(uint64_t& local_index, FrameMetadata& out_meta, uint32_t timeout_ms = 1000);
    void release_read_slot(uint32_t slot_index);

    uint64_t latest_write_index() const noexcept;
    uint64_t total_written() const noexcept;
    uint64_t total_dropped() const noexcept;
    uint32_t num_slots() const noexcept;

    PerformanceTracker& tracker() noexcept { return tracker_; }

private:
    MemoryMappedRegion* region_{nullptr};
    SharedHeader* header_{nullptr};
    PerformanceTracker tracker_;

    bool try_acquire_slot_for_writer(uint32_t slot_idx);
};

} // namespace lerobot::ipc
