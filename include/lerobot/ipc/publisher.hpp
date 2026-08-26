#pragma once

#include "lerobot/ipc/memory_map.hpp"
#include "lerobot/ipc/ring_buffer.hpp"
#include "lerobot/ipc/types.hpp"
#include "lerobot/ipc/stats.hpp"

#include <string>
#include <memory>
#include <cstdint>

namespace lerobot::ipc {

class Publisher {
public:
    explicit Publisher(
        const std::string& channel_name,
        uint32_t num_slots = DEFAULT_NUM_SLOTS,
        OverwritePolicy policy = OverwritePolicy::OVERWRITE_OLDEST);

    ~Publisher() = default;

    Publisher(const Publisher&) = delete;
    Publisher& operator=(const Publisher&) = delete;

    Publisher(Publisher&&) noexcept = default;
    Publisher& operator=(Publisher&&) noexcept = default;

    uint8_t* GetAvailableWritePtr(FrameMetadata& meta, uint32_t timeout_ms = 1000);
    void CommitWrite(size_t bytes_written);

    uint8_t* GetAvailableWritePtr(uint32_t width, uint32_t height, uint32_t channels, SensorDataType type, uint32_t timeout_ms = 1000);
    void CommitWrite(size_t bytes_written, uint64_t timestamp_ns);

    const std::string& channel_name() const noexcept { return region_->name(); }
    uint32_t num_slots() const noexcept { return ring_buffer_->num_slots(); }
    StreamMetrics get_metrics() { return ring_buffer_->tracker().snapshot(); }

private:
    std::unique_ptr<MemoryMappedRegion> region_;
    std::unique_ptr<LockFreeRingBuffer> ring_buffer_;
    FrameMetadata active_meta_{};
    uint32_t active_slot_idx_{0};
    bool is_writing_{false};
};

} // namespace lerobot::ipc
