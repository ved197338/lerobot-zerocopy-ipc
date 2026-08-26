# Hugging Face LeRobot Integration Guide

This guide explains how to integrate `lerobot_zerocopy_ipc` into Hugging Face LeRobot imitation learning and robotic control pipelines.

---

## 1. Step-by-Step Pipeline Integration

### 1.1 In Hardware Driver Process (C++ or Python)
In your bare-metal camera or sensor driver process, create a `Publisher` and stream frames directly into shared memory:

```python
import time
import lerobot_ipc

# Initialize IPC Publisher for front camera
pub = lerobot_ipc.Publisher(
    channel_name="/lerobot_cam_front",
    num_slots=8,
    policy=lerobot_ipc.OverwritePolicy.OVERWRITE_OLDEST
)

# In hardware callback / capture loop:
def on_camera_frame_received(raw_frame_bytes):
    # Obtain zero-copy write buffer (direct shared memory pointer)
    buf = pub.get_write_buffer(width=1920, height=1080, channels=3)
    
    # Direct DMA / memory copy into shared buffer
    buf[...] = raw_frame_bytes
    
    # Commit frame to ring buffer with nanosecond timestamp
    pub.commit_write(buf.nbytes, time.time_ns())
```

---

### 1.2 In LeRobot PyTorch AI Ingestion Pipeline
In your PyTorch policy training or inference loop, wrap the subscriber using `ZeroCopySensorDataset`:

```python
import torch
from torch.utils.data import DataLoader
import lerobot_ipc

# Create zero-copy dataset
dataset = lerobot_ipc.ZeroCopySensorDataset(
    channel_name="/lerobot_cam_front",
    timeout_ms=1000
)

dataloader = DataLoader(dataset, batch_size=None)

# Imitation learning policy inference loop
for sample in dataloader:
    pixel_values = sample["pixel_values"]  # Shape: (3, 1080, 1920) PyTorch Tensor (Zero-Copy)
    timestamp = sample["timestamp_ns"]
    
    # Pass directly into LeRobot PyTorch Policy Model
    actions = policy_model(pixel_values.unsqueeze(0))
```

---

### 1.3 Multi-Modal Telemetry Ingestion (Camera + Tactile Sensors)

```python
import lerobot_ipc

# Multi-channel stream for synchronized camera and tactile inputs
multi_ds = lerobot_ipc.MultiChannelStreamDataset(
    channels=["/lerobot_cam_front", "/lerobot_tactile_left"]
)

for batch in multi_ds:
    cam_tensor = batch["/lerobot_cam_front"]["data"]       # Tensor (3, 1080, 1920)
    tactile_tensor = batch["/lerobot_tactile_left"]["data"] # Tensor (3, 16, 16)
    
    # Train multi-modal ACT or Diffusion Policy
```
