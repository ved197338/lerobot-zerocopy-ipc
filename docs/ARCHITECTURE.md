# Low-Level Systems Architecture: LeRobot Zero-Copy IPC

## Executive Architectural Summary
High-frequency AI imitation learning pipelines in robotics (such as Hugging Face LeRobot) require streaming massive multi-modal telemetry—including 4K RGB camera video at 60 FPS (~24.8 MB/frame) and multi-channel tactile array grids (500–1000 Hz)—from bare-metal hardware drivers directly into PyTorch model ingestion loops. 

Traditional IPC mechanisms in Python rely on serialization (e.g. `multiprocessing.Queue`, `pickle`, gRPC, or ROS2 image transport) which copy memory multiple times across process boundaries and lock Python's Global Interpreter Lock (GIL).

`lerobot_zerocopy_ipc` eliminates these bottlenecks through true **Zero-Copy Inter-Process Communication (IPC)** in Modern C++20 with a pybind11 PyTorch interface.

---

## 🏛️ Core Design Pillars

```
+-----------------------------------------------------------------------------------+
|                        HARDWARE DRIVER PROCESS (C++ / Python)                     |
|                                                                                   |
|  1. Acquire Write Slot (GetAvailableWritePtr)                                     |
|  2. Direct Hardware DMA / Sensor Fill into Mapped Payload RAM                     |
|  3. Commit Write (CommitWrite) -> std::memory_order_release                       |
+-----------------------------------------+-----------------------------------------+
                                          |
                                          v
+-----------------------------------------------------------------------------------+
|                      POSIX SHARED MEMORY REGION (/dev/shm/*)                       |
|                                                                                   |
|  [ SharedHeader (64B aligned) ] [ Slot 0 ] [ Slot 1 ] ... [ Slot N-1 ]             |
|  - Magic: 0x4C45524F424F5431    - Payload: 16 MB Raw RAM Byte Buffer              |
|  - Atomic Write Index          - Metadata: Timestamps, Dimensions, Data Type     |
|  - Active Readers Count        - Atomic Ready Flag & Ref Count                    |
+-----------------------------------------+-----------------------------------------+
                                          |
                                          v
+-----------------------------------------------------------------------------------+
|                     PYTORCH AI TRAINING PROCESS (Python / PyTorch)                 |
|                                                                                   |
|  1. Acquire Read Slot (AcquireReadPtr) -> std::memory_order_acquire (GIL Released)|
|  2. Construct py::capsule wrapping C++ Subscriber Slot Reference                   |
|  3. O(1) Zero-Copy PyTorch Tensor View (torch.from_numpy(arr))                    |
|  4. Automatic Slot Release via Capsule Deleter when Tensor is Garbage Collected   |
+-----------------------------------------------------------------------------------+
```

---

## 1. Linux POSIX Shared Memory API Lifecycle
The memory manager uses standard low-level POSIX system calls:
- `shm_open(name, O_CREAT | O_RDWR | O_EXCL, 0666)`: Allocates volatile RAM segment in `/dev/shm`.
- `ftruncate(fd, required_bytes)`: Reserves physical page boundaries for header and slots.
- `mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0)`: Maps the shared file descriptor into process virtual address space.
- `munmap(ptr, size)` & `close(fd)`: Clean unmapping during teardown.
- `shm_unlink(name)`: Removes filesystem handle from `/dev/shm` to prevent RAM leak accumulation.

---

## 2. Strict Cache-Line Alignment (`alignas(64)`)
To avoid False Sharing across multi-socket CPU cores, every metadata header, slot index, and payload block is strictly aligned to 64-byte cache line boundaries:

```cpp
struct alignas(64) SharedHeader {
    uint64_t magic;
    uint32_t version;
    uint32_t num_slots;
    uint64_t slot_capacity;
    uint32_t overwrite_policy;
    char channel_name[64];

    alignas(64) std::atomic<uint64_t> write_index;
    alignas(64) std::atomic<uint64_t> total_written_frames;
    alignas(64) std::atomic<uint64_t> total_dropped_frames;
    alignas(64) std::atomic<uint32_t> active_readers;
    alignas(64) std::atomic<uint32_t> publisher_pid;

    alignas(64) pthread_mutex_t robust_mutex;
    pthread_cond_t data_cond;
    pthread_cond_t free_cond;
};
```

---

## 3. Lock-Free Atomic Memory Ordering Model
The single-writer multi-reader ring buffer uses C++20 `std::atomic` operations:

- **Publisher Write Commit**:
  1. Payload data written to shared slot payload memory.
  2. `ready_flag.store(SlotState::READY, std::memory_order_release);`
  3. `write_index.fetch_add(1, std::memory_order_release);`

- **Subscriber Read Acquire**:
  1. `uint64_t latest = write_index.load(std::memory_order_acquire);`
  2. Read slot acquired: `ref_count.fetch_add(1, std::memory_order_acq_rel);`
  3. Verify `ready_flag == SlotState::READY`.

---

## 4. True Zero-Copy Memory Lifecycle via pybind11 (`py::capsule`)
When python calls `subscriber.acquire_frame()`, pybind11:
1. Temporarily releases the Python GIL (`py::gil_scoped_release`) while awaiting frame arrival.
2. Obtains raw buffer pointer `const uint8_t*`.
3. Wraps C++ subscriber ref in a `py::capsule`.
4. Creates a zero-copy NumPy array view: `py::array_t<uint8_t>(shape, strides, ptr, capsule)`.
5. When PyTorch finishes batch processing and garbage collects the NumPy array, Python's GC triggers the capsule deleter, executing `ReleaseReadPtr(slot_index)`.

---

## 5. Overwrite Policy & Slow-Reader Handling
- `OVERWRITE_OLDEST` (Default / Ring Buffer Mode): Real-time robotics priority. If PyTorch GPU forward pass stalls, publisher continues writing to slot `write_index % num_slots`. Slow subscriber detects sequence gap and updates drop statistics.
- `BLOCK_PRODUCER` (Queue Mode): Strict data integrity. Publisher blocks or yields until reader decrements `ref_count`.
- `REJECT_WRITE` (Drop Mode): Non-blocking publisher drops current frame immediately if buffer is full.

---

## 6. Crash Safety & Zombie RAM Prevention
- `MemoryMappedRegion` destructor automatically unlinks `/dev/shm/lerobot_*` entries.
- POSIX Signal Handlers (`SIGINT`, `SIGTERM`, `SIGBUS`, `SIGSEGV`) automatically catch interrupts and unlink active shared memory segments.
- Process-shared robust mutexes (`PTHREAD_MUTEX_ROBUST`) automatically recover lock consistency if a publisher crashes mid-write.
