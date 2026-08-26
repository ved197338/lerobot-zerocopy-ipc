#include "lerobot/ipc/ring_buffer.hpp"
#include "lerobot/ipc/logger.hpp"
#include <thread>
#include <chrono>

namespace lerobot::ipc {

LockFreeRingBuffer::LockFreeRingBuffer(MemoryMappedRegion* region)
    : region_(region), header_(region ? region->header() : nullptr) {
    if (!region_ || !header_) {
        throw IPCException(ErrorCode::NOT_INITIALIZED, "Invalid memory region provided to LockFreeRingBuffer");
    }
}

uint64_t LockFreeRingBuffer::latest_write_index() const noexcept {
    return header_->write_index.load(std::memory_order_acquire);
}

uint64_t LockFreeRingBuffer::total_written() const noexcept {
    return header_->total_written_frames.load(std::memory_order_relaxed);
}

uint64_t LockFreeRingBuffer::total_dropped() const noexcept {
    return header_->total_dropped_frames.load(std::memory_order_relaxed);
}

uint32_t LockFreeRingBuffer::num_slots() const noexcept {
    return header_->num_slots;
}

bool LockFreeRingBuffer::try_acquire_slot_for_writer(uint32_t slot_idx) {
    SharedSlot* s = region_->slot(slot_idx);
    if (!s) return false;

    uint32_t state = s->ready_flag.load(std::memory_order_acquire);
    uint32_t active_refs = s->ref_count.load(std::memory_order_acquire);

    // If slot is being read, we cannot write to it unless OVERWRITE policy demands skipping
    if (active_refs > 0) {
        return false;
    }

    uint32_t expected = state;
    if (s->ready_flag.compare_exchange_strong(expected, static_cast<uint32_t>(SlotState::WRITING), std::memory_order_acq_rel)) {
        return true;
    }

    return false;
}

uint8_t* LockFreeRingBuffer::acquire_write_slot(FrameMetadata& out_meta, uint32_t timeout_ms) {
    uint64_t curr_write_idx = header_->write_index.load(std::memory_order_relaxed);
    uint32_t slot_idx = static_cast<uint32_t>(curr_write_idx % header_->num_slots);
    OverwritePolicy policy = static_cast<OverwritePolicy>(header_->overwrite_policy);

    auto start_time = std::chrono::steady_clock::now();

    while (true) {
        if (try_acquire_slot_for_writer(slot_idx)) {
            SharedSlot* s = region_->slot(slot_idx);
            out_meta.slot_index = slot_idx;
            out_meta.sequence_id = curr_write_idx + 1;
            return s->payload;
        }

        if (policy == OverwritePolicy::REJECT_WRITE) {
            header_->total_dropped_frames.fetch_add(1, std::memory_order_relaxed);
            tracker_.record_drop(1);
            throw LockFreeBufferException(ErrorCode::BUFFER_FULL, "Buffer slot is locked by slow readers (REJECT_WRITE policy)");
        }

        if (policy == OverwritePolicy::OVERWRITE_OLDEST) {
            // Force acquire: Reader will detect slot modification via sequence_id gap
            SharedSlot* s = region_->slot(slot_idx);
            s->ready_flag.store(static_cast<uint32_t>(SlotState::WRITING), std::memory_order_release);
            header_->total_dropped_frames.fetch_add(1, std::memory_order_relaxed);
            tracker_.record_drop(1);

            out_meta.slot_index = slot_idx;
            out_meta.sequence_id = curr_write_idx + 1;
            return s->payload;
        }

        // BLOCK_PRODUCER mode: busy loop with pause / yielding until timeout
        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - start_time).count();

        if (elapsed >= timeout_ms) {
            header_->total_dropped_frames.fetch_add(1, std::memory_order_relaxed);
            tracker_.record_drop(1);
            throw TimeoutException("Timeout waiting for free slot in BLOCK_PRODUCER mode");
        }

        std::this_thread::yield();
    }
}

void LockFreeRingBuffer::commit_write(uint32_t slot_index, const FrameMetadata& metadata) {
    SharedSlot* s = region_->slot(slot_index);
    if (!s) {
        throw LockFreeBufferException(ErrorCode::INVALID_ARGUMENT, "Invalid slot index on commit_write");
    }

    s->metadata = metadata;
    s->metadata.slot_index = slot_index;

    // Release fence to guarantee payload memory writes are visible before setting state to READY
    s->ready_flag.store(static_cast<uint32_t>(SlotState::READY), std::memory_order_release);

    header_->write_index.fetch_add(1, std::memory_order_release);
    header_->total_written_frames.fetch_add(1, std::memory_order_relaxed);

    tracker_.record_publish(metadata.payload_bytes);
}

const uint8_t* LockFreeRingBuffer::acquire_read_slot(uint64_t& local_index, FrameMetadata& out_meta, uint32_t timeout_ms) {
    auto start_time = std::chrono::steady_clock::now();

    while (true) {
        uint64_t latest_idx = header_->write_index.load(std::memory_order_acquire);

        if (latest_idx > local_index) {
            // Reader fell behind beyond total capacity: fast-forward to latest available frame
            if (latest_idx - local_index > header_->num_slots) {
                uint64_t skipped = latest_idx - local_index - header_->num_slots;
                tracker_.record_drop(skipped);
                local_index = latest_idx - 1;
            }

            uint32_t slot_idx = static_cast<uint32_t>(local_index % header_->num_slots);
            SharedSlot* s = region_->slot(slot_idx);

            if (s && s->ready_flag.load(std::memory_order_acquire) == static_cast<uint32_t>(SlotState::READY)) {
                // Increment reference count to prevent writer from altering payload while we read
                s->ref_count.fetch_add(1, std::memory_order_acq_rel);

                // Double check slot didn't change state during ref increment
                if (s->ready_flag.load(std::memory_order_acquire) == static_cast<uint32_t>(SlotState::READY)) {
                    out_meta = s->metadata;
                    local_index++;
                    tracker_.record_read(out_meta.payload_bytes);
                    return s->payload;
                }

                // If state changed, release ref and retry
                s->ref_count.fetch_sub(1, std::memory_order_acq_rel);
            }
        }

        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - start_time).count();

        if (elapsed >= timeout_ms) {
            return nullptr;
        }

        std::this_thread::yield();
    }
}

void LockFreeRingBuffer::release_read_slot(uint32_t slot_index) {
    SharedSlot* s = region_->slot(slot_index);
    if (s) {
        s->ref_count.fetch_sub(1, std::memory_order_acq_rel);
    }
}

} // namespace lerobot::ipc
