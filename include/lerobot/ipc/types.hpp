#pragma once

#include <cstdint>
#include <cstddef>
#include <atomic>
#include <pthread.h>
#include <array>
#include <string_view>

namespace lerobot::ipc {

constexpr uint64_t LEROBOT_IPC_MAGIC = 0x4C45524F424F5431ULL; // "LEROBOT1"
constexpr uint32_t LEROBOT_IPC_VERSION = 1;
constexpr size_t DEFAULT_SLOT_CAPACITY = 16 * 1024 * 1024; // 16 MB default slot size
constexpr uint32_t DEFAULT_NUM_SLOTS = 8;
constexpr size_t CACHE_LINE_SIZE = 64;
constexpr size_t MAX_CHANNEL_NAME_LEN = 64;

enum class OverwritePolicy : uint32_t {
    OVERWRITE_OLDEST = 0, // Ring Buffer Mode: overwrite unread frames when buffer is full
    BLOCK_PRODUCER = 1,   // Queue Mode: block writer until space is freed by readers
    REJECT_WRITE = 2      // Drop Mode: reject write immediately if buffer is full
};

enum class SensorDataType : uint32_t {
    UNKNOWN = 0,
    RGB_8U = 1,
    RGB_16U = 2,
    DEPTH_32F = 3,
    TACTILE_GRID_32F = 4,
    IMU_TELEMETRY = 5,
    POINT_CLOUD_32F = 6,
    RAW_BYTES = 7
};

enum class SlotState : uint32_t {
    FREE = 0,
    WRITING = 1,
    READY = 2,
    READING = 3
};

#pragma pack(push, 1)
struct alignas(64) FrameMetadata {
    uint64_t timestamp_ns;
    uint64_t sequence_id;
    uint32_t width;
    uint32_t height;
    uint32_t channels;
    uint32_t bytes_per_element;
    uint32_t data_type;
    uint32_t payload_bytes;
    uint32_t slot_index;
    uint32_t reserved[6];
};
#pragma pack(pop)

struct alignas(CACHE_LINE_SIZE) SharedSlot {
    FrameMetadata metadata;
    alignas(CACHE_LINE_SIZE) std::atomic<uint32_t> ready_flag;
    alignas(CACHE_LINE_SIZE) std::atomic<uint32_t> ref_count;
    alignas(CACHE_LINE_SIZE) uint8_t payload[DEFAULT_SLOT_CAPACITY];
};

struct alignas(CACHE_LINE_SIZE) SharedHeader {
    uint64_t magic;
    uint32_t version;
    uint32_t num_slots;
    uint64_t slot_capacity;
    uint32_t overwrite_policy;
    char channel_name[MAX_CHANNEL_NAME_LEN];

    alignas(CACHE_LINE_SIZE) std::atomic<uint64_t> write_index;
    alignas(CACHE_LINE_SIZE) std::atomic<uint64_t> total_written_frames;
    alignas(CACHE_LINE_SIZE) std::atomic<uint64_t> total_dropped_frames;
    alignas(CACHE_LINE_SIZE) std::atomic<uint32_t> active_readers;
    alignas(CACHE_LINE_SIZE) std::atomic<uint32_t> publisher_pid;

    alignas(CACHE_LINE_SIZE) pthread_mutex_t robust_mutex;
    pthread_cond_t data_cond;
    pthread_cond_t free_cond;
};

} // namespace lerobot::ipc
