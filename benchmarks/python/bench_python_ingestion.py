import time
import torch
import numpy as np
import lerobot_ipc

def benchmark_zerocopy_vs_copy(num_iterations: int = 1000):
    ch_name = "/bench_py_zerocopy"
    pub = lerobot_ipc.Publisher(ch_name, num_slots=8)
    sub = lerobot_ipc.Subscriber(ch_name, timeout_ms=2000)

    width, height, channels = 3840, 2160, 3 # 4K RGB resolution (~24.8MB)
    
    # 1. Zero-Copy Benchmark
    start_zc = time.perf_counter()
    for i in range(num_iterations):
        wbuf = pub.get_write_buffer(width, height, channels)
        pub.commit_write(wbuf.nbytes, time.time_ns())
        
        frame = sub.acquire_frame(timeout_ms=1000)
        tensor = lerobot_ipc.numpy_to_torch_zerocopy(frame["data"])
        # Perform trivial tensor op to ensure memory touch
        _ = tensor[0, 0, 0].item()
        sub.release_frame(frame["metadata"].slot_index)
    duration_zc = time.perf_counter() - start_zc
    fps_zc = num_iterations / duration_zc
    bandwidth_gbps_zc = (num_iterations * 24.88) / (duration_zc * 1024)

    # 2. Standard Copying Benchmark
    start_cp = time.perf_counter()
    dummy_np = np.zeros((height, width, channels), dtype=np.uint8)
    for i in range(num_iterations):
        # Deep copy simulated data
        copied_np = np.copy(dummy_np)
        tensor_cp = torch.from_numpy(copied_np).clone()
        _ = tensor_cp[0, 0, 0].item()
    duration_cp = time.perf_counter() - start_cp
    fps_cp = num_iterations / duration_cp
    bandwidth_gbps_cp = (num_iterations * 24.88) / (duration_cp * 1024)

    print("=" * 60)
    print(" 🚀 4K VIDEO FRAME INGESTION BENCHMARK RESULTS")
    print("=" * 60)
    print(f"Zero-Copy IPC Stream   : {fps_zc:.1f} FPS | {bandwidth_gbps_zc:.2f} GB/s | {duration_zc*1000/num_iterations:.2f} ms/frame")
    print(f"Standard Memory Copy   : {fps_cp:.1f} FPS | {bandwidth_gbps_cp:.2f} GB/s | {duration_cp*1000/num_iterations:.2f} ms/frame")
    print(f"Speedup Factor         : {fps_zc / fps_cp:.2f}x Faster")
    print("=" * 60)

if __name__ == "__main__":
    benchmark_zerocopy_vs_copy(num_iterations=200)
