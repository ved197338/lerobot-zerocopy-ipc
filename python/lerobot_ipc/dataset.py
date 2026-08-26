import time
from typing import Iterator, Dict, Any, Optional, List
import torch
from torch.utils.data import IterableDataset
import numpy as np

from ._lerobot_ipc_cpp import Subscriber, TimeoutException
from .utils import numpy_to_torch_zerocopy

class ZeroCopySensorDataset(IterableDataset):
    """
    PyTorch IterableDataset streaming high-frequency sensor frames directly from
    shared memory into PyTorch tensors without GIL contention or memory copies.
    """
    def __init__(self, channel_name: str, timeout_ms: int = 2000, max_frames: Optional[int] = None):
        super().__init__()
        self.channel_name = channel_name
        self.timeout_ms = timeout_ms
        self.max_frames = max_frames
        self.subscriber: Optional[Subscriber] = None

    def _init_subscriber(self):
        if self.subscriber is None:
            self.subscriber = Subscriber(self.channel_name, self.timeout_ms)

    def __iter__(self) -> Iterator[Dict[str, Any]]:
        self._init_subscriber()
        frame_count = 0

        while True:
            if self.max_frames is not None and frame_count >= self.max_frames:
                break

            try:
                frame_data = self.subscriber.acquire_frame(self.timeout_ms)
                if frame_data is None:
                    continue

                meta = frame_data["metadata"]
                np_arr = frame_data["data"]

                tensor = numpy_to_torch_zerocopy(np_arr)
                if tensor.ndim == 3:
                    # Convert HWC to PyTorch standard CHW (3, H, W)
                    tensor = tensor.permute(2, 0, 1)

                frame_count += 1
                yield {
                    "pixel_values": tensor,
                    "timestamp_ns": meta.timestamp_ns,
                    "sequence_id": meta.sequence_id,
                    "width": meta.width,
                    "height": meta.height,
                    "data_type": meta.data_type,
                }
            except TimeoutException:
                continue

class MultiChannelStreamDataset(IterableDataset):
    """
    Synchronized Multi-Channel Dataset for LeRobot multi-modal sensors (e.g. RGB camera + Tactile grid + Joint states).
    """
    def __init__(self, channels: List[str], timeout_ms: int = 2000):
        super().__init__()
        self.channels = channels
        self.timeout_ms = timeout_ms
        self.subscribers: Dict[str, Subscriber] = {}

    def _init_subscribers(self):
        for ch in self.channels:
            if ch not in self.subscribers:
                self.subscribers[ch] = Subscriber(ch, self.timeout_ms)

    def __iter__(self) -> Iterator[Dict[str, Any]]:
        self._init_subscribers()

        while True:
            sample_batch = {}
            all_acquired = True

            for ch, sub in self.subscribers.items():
                frame = sub.acquire_frame(self.timeout_ms)
                if frame is None:
                    all_acquired = False
                    break

                meta = frame["metadata"]
                tensor = numpy_to_torch_zerocopy(frame["data"])
                if tensor.ndim == 3:
                    tensor = tensor.permute(2, 0, 1)

                sample_batch[ch] = {
                    "data": tensor,
                    "timestamp_ns": meta.timestamp_ns,
                    "sequence_id": meta.sequence_id,
                }

            if all_acquired:
                yield sample_batch
