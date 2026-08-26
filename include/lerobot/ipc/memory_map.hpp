#pragma once

#include "lerobot/ipc/types.hpp"
#include "lerobot/ipc/error.hpp"
#include <string>
#include <memory>
#include <atomic>
#include <csignal>

namespace lerobot::ipc {

class MemoryMappedRegion {
public:
    MemoryMappedRegion(std::string name, uint32_t num_slots, OverwritePolicy policy, bool create_owner);
    ~MemoryMappedRegion();

    MemoryMappedRegion(const MemoryMappedRegion&) = delete;
    MemoryMappedRegion& operator=(const MemoryMappedRegion&) = delete;
    MemoryMappedRegion(MemoryMappedRegion&&) noexcept;
    MemoryMappedRegion& operator=(MemoryMappedRegion&&) noexcept;

    void* data() noexcept { return mapped_ptr_; }
    const void* data() const noexcept { return mapped_ptr_; }
    size_t size() const noexcept { return mapped_size_; }
    const std::string& name() const noexcept { return shm_name_; }
    bool is_owner() const noexcept { return is_owner_; }

    SharedHeader* header() noexcept { return reinterpret_cast<SharedHeader*>(mapped_ptr_); }
    const SharedHeader* header() const noexcept { return reinterpret_cast<const SharedHeader*>(mapped_ptr_); }

    SharedSlot* slot(uint32_t index) noexcept {
        if (index >= header()->num_slots) return nullptr;
        uint8_t* base = reinterpret_cast<uint8_t*>(mapped_ptr_) + sizeof(SharedHeader);
        return reinterpret_cast<SharedSlot*>(base + index * sizeof(SharedSlot));
    }

    const SharedSlot* slot(uint32_t index) const noexcept {
        if (index >= header()->num_slots) return nullptr;
        const uint8_t* base = reinterpret_cast<const uint8_t*>(mapped_ptr_) + sizeof(SharedHeader);
        return reinterpret_cast<const SharedSlot*>(base + index * sizeof(SharedSlot));
    }

    void unlink();

    static void register_signal_handlers();
    static void cleanup_registered_regions();

private:
    std::string shm_name_;
    int fd_{-1};
    void* mapped_ptr_{nullptr};
    size_t mapped_size_{0};
    bool is_owner_{false};
    bool unlinked_{false};

    void map_shared_memory(size_t required_size);
    void unmap_and_close();
    static std::string normalize_name(const std::string& name);
};

class SharedMemoryManager {
public:
    static std::unique_ptr<MemoryMappedRegion> create_publisher_region(
        const std::string& channel_name,
        uint32_t num_slots = DEFAULT_NUM_SLOTS,
        OverwritePolicy policy = OverwritePolicy::OVERWRITE_OLDEST);

    static std::unique_ptr<MemoryMappedRegion> attach_subscriber_region(
        const std::string& channel_name,
        uint32_t timeout_ms = 5000);
};

} // namespace lerobot::ipc
