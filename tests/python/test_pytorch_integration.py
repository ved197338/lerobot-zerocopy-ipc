import time
import threading
import torch
import lerobot_ipc

def test_pytorch_iterable_dataset():
    ch_name = "/test_pytorch_ds"
    producer = lerobot_ipc.CameraProducer(channel_name=ch_name, width=640, height=480, fps=100)
    producer.start()

    time.sleep(0.1)

    dataset = lerobot_ipc.ZeroCopySensorDataset(ch_name, timeout_ms=1000, max_frames=5)
    dataloader = torch.utils.data.DataLoader(dataset, batch_size=None)

    count = 0
    for sample in dataloader:
        pixel_values = sample["pixel_values"]
        assert isinstance(pixel_values, torch.Tensor)
        assert pixel_values.shape == (3, 480, 640)
        count += 1

    producer.stop()
    assert count == 5
    print("PyTorch IterableDataset integration test passed!")

if __name__ == "__main__":
    test_pytorch_iterable_dataset()
