#include "lerobot/ipc/memory_map.hpp"
#include "lerobot/ipc/logger.hpp"

#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <cstring>
#include <cerrno>
#include <vector>
#include <mutex>
#include <thread>
#include <chrono>

namespace lerobot::ipc {

static std::mutex g_signal_mutex;
static std::vector<MemoryMappedRegion*> g_active_regions;
static std::atomic<bool> g_signals_registered{false};

MemoryMappedRegion::MemoryMappedRegion(std::string name, uint32_t num_slots, OverwritePolicy policy, bool create_owner)
    : shm_name_(normalize_name(name)), is_owner_(create_owner) {

    size_t required_size = sizeof(SharedHeader) + static_cast<size_t>(num_slots) * sizeof(SharedSlot);

    if (is_owner_) {
        // Unlink old segment if leftover from a crash
        ::shm_unlink(shm_name_.c_str());

        fd_ = ::shm_open(shm_name_.c_str(), O_CREAT | O_RDWR | O_EXCL, 0666);
        if (fd_ < 0) {
            throw SharedMemoryException(ErrorCode::SHM_OPEN_FAILED, "Failed to create shm segment " + shm_name_, errno);
        }

        if (::ftruncate(fd_, static_cast<off_t>(required_size)) < 0) {
            ::close(fd_);
            ::shm_unlink(shm_name_.c_str());
            throw SharedMemoryException(ErrorCode::FTRUNCATE_FAILED, "Failed to ftruncate shm segment " + shm_name_ + " to size " + std::to_string(required_size), errno);
        }

        map_shared_memory(required_size);

        // Initialize header
        SharedHeader* hdr = header();
        std::memset(hdr, 0, sizeof(SharedHeader));
        hdr->magic = LEROBOT_IPC_MAGIC;
        hdr->version = LEROBOT_IPC_VERSION;
        hdr->num_slots = num_slots;
        hdr->slot_capacity = DEFAULT_SLOT_CAPACITY;
        hdr->overwrite_policy = static_cast<uint32_t>(policy);
        hdr->publisher_pid.store(getpid(), std::memory_order_relaxed);
        hdr->write_index.store(0, std::memory_order_relaxed);
        hdr->total_written_frames.store(0, std::memory_order_relaxed);
        hdr->total_dropped_frames.store(0, std::memory_order_relaxed);
        hdr->active_readers.store(0, std::memory_order_relaxed);

        std::strncpy(hdr->channel_name, name.c_str(), MAX_CHANNEL_NAME_LEN - 1);

        // Initialize slots
        for (uint32_t i = 0; i < num_slots; ++i) {
            SharedSlot* s = slot(i);
            s->ready_flag.store(static_cast<uint32_t>(SlotState::FREE), std::memory_order_relaxed);
            s->ref_count.store(0, std::memory_order_relaxed);
            s->metadata.slot_index = i;
        }

        IPC_LOG_INFO("Successfully created shared memory region ", shm_name_, " (Size: ", required_size, " bytes, Slots: ", num_slots, ")");
    } else {
        fd_ = ::shm_open(shm_name_.c_str(), O_RDWR, 0666);
        if (fd_ < 0) {
            throw SharedMemoryException(ErrorCode::SHM_OPEN_FAILED, "Failed to open existing shm segment " + shm_name_, errno);
        }

        struct stat st;
        if (::fstat(fd_, &st) < 0) {
            ::close(fd_);
            throw SharedMemoryException(ErrorCode::SHM_OPEN_FAILED, "Failed to fstat shm segment " + shm_name_, errno);
        }

        map_shared_memory(st.st_size);

        SharedHeader* hdr = header();
        if (hdr->magic != LEROBOT_IPC_MAGIC) {
            unmap_and_close();
            throw SharedMemoryException(ErrorCode::INVALID_MAGIC, "Invalid magic number in shm segment " + shm_name_);
        }
        if (hdr->version != LEROBOT_IPC_VERSION) {
            unmap_and_close();
            throw SharedMemoryException(ErrorCode::VERSION_MISMATCH, "Version mismatch in shm segment " + shm_name_);
        }

        IPC_LOG_INFO("Successfully attached to shared memory region ", shm_name_, " (Size: ", st.st_size, " bytes, Slots: ", hdr->num_slots, ")");
    }

    register_signal_handlers();
    {
        std::lock_guard<std::mutex> lock(g_signal_mutex);
        g_active_regions.push_back(this);
    }
}

MemoryMappedRegion::~MemoryMappedRegion() {
    {
        std::lock_guard<std::mutex> lock(g_signal_mutex);
        for (auto it = g_active_regions.begin(); it != g_active_regions.end(); ++it) {
            if (*it == this) {
                g_active_regions.erase(it);
                break;
            }
        }
    }
    unmap_and_close();
    if (is_owner_ && !unlinked_) {
        unlink();
    }
}

MemoryMappedRegion::MemoryMappedRegion(MemoryMappedRegion&& other) noexcept
    : shm_name_(std::move(other.shm_name_)),
      fd_(other.fd_),
      mapped_ptr_(other.mapped_ptr_),
      mapped_size_(other.mapped_size_),
      is_owner_(other.is_owner_),
      unlinked_(other.unlinked_) {
    other.fd_ = -1;
    other.mapped_ptr_ = nullptr;
    other.mapped_size_ = 0;
    other.is_owner_ = false;

    std::lock_guard<std::mutex> lock(g_signal_mutex);
    for (auto& ptr : g_active_regions) {
        if (ptr == &other) {
            ptr = this;
            break;
        }
    }
}

MemoryMappedRegion& MemoryMappedRegion::operator=(MemoryMappedRegion&& other) noexcept {
    if (this != &other) {
        unmap_and_close();
        if (is_owner_ && !unlinked_) {
            unlink();
        }

        shm_name_ = std::move(other.shm_name_);
        fd_ = other.fd_;
        mapped_ptr_ = other.mapped_ptr_;
        mapped_size_ = other.mapped_size_;
        is_owner_ = other.is_owner_;
        unlinked_ = other.unlinked_;

        other.fd_ = -1;
        other.mapped_ptr_ = nullptr;
        other.mapped_size_ = 0;
        other.is_owner_ = false;

        std::lock_guard<std::mutex> lock(g_signal_mutex);
        for (auto& ptr : g_active_regions) {
            if (ptr == &other) {
                ptr = this;
                break;
            }
        }
    }
    return *this;
}

void MemoryMappedRegion::map_shared_memory(size_t required_size) {
    mapped_ptr_ = ::mmap(nullptr, required_size, PROT_READ | PROT_WRITE, MAP_SHARED, fd_, 0);
    if (mapped_ptr_ == MAP_FAILED) {
        mapped_ptr_ = nullptr;
        ::close(fd_);
        fd_ = -1;
        throw SharedMemoryException(ErrorCode::MMAP_FAILED, "Failed to mmap shm segment " + shm_name_ + " of size " + std::to_string(required_size), errno);
    }
    mapped_size_ = required_size;
}

void MemoryMappedRegion::unmap_and_close() {
    if (mapped_ptr_ && mapped_size_ > 0) {
        ::munmap(mapped_ptr_, mapped_size_);
        mapped_ptr_ = nullptr;
        mapped_size_ = 0;
    }
    if (fd_ >= 0) {
        ::close(fd_);
        fd_ = -1;
    }
}

void MemoryMappedRegion::unlink() {
    if (!unlinked_ && !shm_name_.empty()) {
        ::shm_unlink(shm_name_.c_str());
        unlinked_ = true;
        IPC_LOG_INFO("Unlinked shared memory region ", shm_name_);
    }
}

std::string MemoryMappedRegion::normalize_name(const std::string& name) {
    if (name.empty()) {
        return "/lerobot_ipc_default";
    }
    if (name[0] != '/') {
        return "/" + name;
    }
    return name;
}

static void signal_handler_cleanup(int sig) {
    std::lock_guard<std::mutex> lock(g_signal_mutex);
    for (auto* region : g_active_regions) {
        if (region && region->is_owner()) {
            region->unlink();
        }
    }
    // Re-raise standard signal
    struct sigaction sa;
    sa.sa_handler = SIG_DFL;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;
    sigaction(sig, &sa, nullptr);
    raise(sig);
}

void MemoryMappedRegion::register_signal_handlers() {
    bool expected = false;
    if (!g_signals_registered.compare_exchange_strong(expected, true)) {
        return;
    }

    struct sigaction sa;
    sa.sa_handler = signal_handler_cleanup;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;

    sigaction(SIGINT, &sa, nullptr);
    sigaction(SIGTERM, &sa, nullptr);
    sigaction(SIGBUS, &sa, nullptr);
}

void MemoryMappedRegion::cleanup_registered_regions() {
    std::lock_guard<std::mutex> lock(g_signal_mutex);
    for (auto* region : g_active_regions) {
        if (region && region->is_owner()) {
            region->unlink();
        }
    }
}

std::unique_ptr<MemoryMappedRegion> SharedMemoryManager::create_publisher_region(
    const std::string& channel_name, uint32_t num_slots, OverwritePolicy policy) {
    return std::make_unique<MemoryMappedRegion>(channel_name, num_slots, policy, true);
}

std::unique_ptr<MemoryMappedRegion> SharedMemoryManager::attach_subscriber_region(
    const std::string& channel_name, uint32_t timeout_ms) {

    auto start = std::chrono::steady_clock::now();
    std::string norm_name = channel_name.empty() || channel_name[0] != '/' ? "/" + channel_name : channel_name;

    while (true) {
        try {
            return std::make_unique<MemoryMappedRegion>(norm_name, 0, OverwritePolicy::OVERWRITE_OLDEST, false);
        } catch (const SharedMemoryException& e) {
            auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now() - start).count();
            if (elapsed >= timeout_ms) {
                throw TimeoutException("Timed out after " + std::to_string(timeout_ms) + " ms waiting to attach to SHM channel " + norm_name);
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
    }
}

} // namespace lerobot::ipc
