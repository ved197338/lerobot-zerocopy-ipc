#include "lerobot/ipc/subscriber.hpp"
#include "lerobot/ipc/logger.hpp"

namespace lerobot::ipc {

Subscriber::Subscriber(const std::string& channel_name, uint32_t timeout_ms) {
    region_ = SharedMemoryManager::attach_subscriber_region(channel_name, timeout_ms);
    ring_buffer_ = std::make_unique<LockFreeRingBuffer>(region_.get());

    // Register reader in shared header
    region_->header()->active_readers.fetch_add(1, std::memory_order_relaxed);

    // Initialize local read index to latest available frame
    local_index_ = ring_buffer_->latest_write_index();
    IPC_LOG_INFO("Subscriber attached to channel: ", region_->name(), " (Initial read index: ", local_index_, ")");
}

Subscriber::~Subscriber() {
    if (region_ && region_->header()) {
        region_->header()->active_readers.fetch_sub(1, std::memory_order_relaxed);
    }
}

const uint8_t* Subscriber::AcquireReadPtr(FrameMetadata& out_meta, uint32_t timeout_ms) {
    if (is_reading_) {
        ReleaseReadPtr();
    }

    const uint8_t* ptr = ring_buffer_->acquire_read_slot(local_index_, out_meta, timeout_ms);
    if (ptr) {
        active_read_slot_idx_ = out_meta.slot_index;
        is_reading_ = true;
    }
    return ptr;
}

const uint8_t* Subscriber::AcquireReadPtr(uint64_t& out_timestamp, uint32_t timeout_ms) {
    FrameMetadata meta;
    const uint8_t* ptr = AcquireReadPtr(meta, timeout_ms);
    if (ptr) {
        out_timestamp = meta.timestamp_ns;
    }
    return ptr;
}

void Subscriber::ReleaseReadPtr() {
    if (is_reading_) {
        ring_buffer_->release_read_slot(active_read_slot_idx_);
        is_reading_ = false;
    }
}

void Subscriber::ReleaseReadPtr(uint32_t slot_index) {
    ring_buffer_->release_read_slot(slot_index);
    if (is_reading_ && slot_index == active_read_slot_idx_) {
        is_reading_ = false;
    }
}

} // namespace lerobot::ipc
