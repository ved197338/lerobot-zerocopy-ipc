import time
import torch
import lerobot_ipc

def run_end_to_end_lerobot_pipeline():
    cam_channel = "/lerobot_cam_front"
    tactile_channel = "/lerobot_tactile_left"

    cam_producer = lerobot_ipc.CameraProducer(channel_name=cam_channel, width=1920, height=1080, fps=60)
    tactile_producer = lerobot_ipc.TactileProducer(channel_name=tactile_channel, frequency_hz=500)

    cam_producer.start()
    tactile_producer.start()

    time.sleep(0.2)

    multi_dataset = lerobot_ipc.MultiChannelStreamDataset([cam_channel, tactile_channel], timeout_ms=2000)

    start_time = time.perf_counter()
    num_samples = 100

    print("Streaming synchronized multi-modal sensor frames into PyTorch pipeline...")
    for i, batch in enumerate(multi_dataset):
        cam_frame = batch[cam_channel]["data"]
        tactile_frame = batch[tactile_channel]["data"]
        
        assert isinstance(cam_frame, torch.Tensor)
        assert isinstance(tactile_frame, torch.Tensor)

        if i >= num_samples - 1:
            break

    elapsed = time.perf_counter() - start_time
    fps = num_samples / elapsed

    cam_producer.stop()
    tactile_producer.stop()

    print("\nEnd-to-End Multi-Modal LeRobot Ingestion Benchmark Passed!")
    print(f"Throughput: {fps:.1f} Multi-Modal Samples / sec across camera + tactile sensor grid.")

if __name__ == "__main__":
    run_end_to_end_lerobot_pipeline()
