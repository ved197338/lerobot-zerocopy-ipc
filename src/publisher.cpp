#include "lerobot/ipc/publisher.hpp"
#include "lerobot/ipc/logger.hpp"
#include <chrono>

namespace lerobot::ipc {

Publisher::Publisher(const std::string& channel_name, uint32_t num_slots, OverwritePolicy policy) {
    region_ = SharedMemoryManager::create_publisher_region(channel_name, num_slots, policy);
    ring_buffer_ = std::make_unique<LockFreeRingBuffer>(region_.get());
    IPC_LOG_INFO("Publisher initialized for channel: ", region_->name());
}

uint8_t* Publisher::GetAvailableWritePtr(FrameMetadata& meta, uint32_t timeout_ms) {
    if (is_writing_) {
        throw LockFreeBufferException(ErrorCode::SLOT_LOCKED, "Previous write on channel " + region_->name() + " was not committed!");
    }

    uint8_t* ptr = ring_buffer_->acquire_write_slot(meta, timeout_ms);
    active_meta_ = meta;
    active_slot_idx_ = meta.slot_index;
    is_writing_ = true;
    return ptr;
}

uint8_t* Publisher::GetAvailableWritePtr(uint32_t width, uint32_t height, uint32_t channels, SensorDataType type, uint32_t timeout_ms) {
    FrameMetadata meta{};
    meta.width = width;
    meta.height = height;
    meta.channels = channels;
    meta.data_type = static_cast<uint32_t>(type);
    meta.bytes_per_element = 1;

    return GetAvailableWritePtr(meta, timeout_ms);
}

void Publisher::CommitWrite(size_t bytes_written) {
    auto now_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(
        std::chrono::high_resolution_clock::now().time_since_epoch()).count();
    CommitWrite(bytes_written, static_cast<uint64_t>(now_ns));
}

void Publisher::CommitWrite(size_t bytes_written, uint64_t timestamp_ns) {
    if (!is_writing_) {
        throw LockFreeBufferException(ErrorCode::NOT_INITIALIZED, "Call to CommitWrite without active GetAvailableWritePtr");
    }

    active_meta_.payload_bytes = static_cast<uint32_t>(bytes_written);
    active_meta_.timestamp_ns = timestamp_ns;

    ring_buffer_->commit_write(active_slot_idx_, active_meta_);
    is_writing_ = false;
}

} // namespace lerobot::ipc
