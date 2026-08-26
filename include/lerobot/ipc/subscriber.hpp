#pragma once

#include "lerobot/ipc/memory_map.hpp"
#include "lerobot/ipc/ring_buffer.hpp"
#include "lerobot/ipc/types.hpp"
#include "lerobot/ipc/stats.hpp"

#include <string>
#include <memory>
#include <cstdint>

namespace lerobot::ipc {

class Subscriber {
public:
    explicit Subscriber(const std::string& channel_name, uint32_t timeout_ms = 5000);
    ~Subscriber();

    Subscriber(const Subscriber&) = delete;
    Subscriber& operator=(const Subscriber&) = delete;

    Subscriber(Subscriber&&) noexcept = default;
    Subscriber& operator=(Subscriber&&) noexcept = default;

    const uint8_t* AcquireReadPtr(FrameMetadata& out_meta, uint32_t timeout_ms = 1000);
    const uint8_t* AcquireReadPtr(uint64_t& out_timestamp, uint32_t timeout_ms = 1000);
    void ReleaseReadPtr();
    void ReleaseReadPtr(uint32_t slot_index);

    const std::string& channel_name() const noexcept { return region_->name(); }
    uint64_t local_sequence() const noexcept { return local_index_; }
    StreamMetrics get_metrics() { return ring_buffer_->tracker().snapshot(); }

private:
    std::unique_ptr<MemoryMappedRegion> region_;
    std::unique_ptr<LockFreeRingBuffer> ring_buffer_;
    uint64_t local_index_{0};
    uint32_t active_read_slot_idx_{0};
    bool is_reading_{false};
};

} // namespace lerobot::ipc
