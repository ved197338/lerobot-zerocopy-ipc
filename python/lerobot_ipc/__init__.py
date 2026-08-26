import sys
from pathlib import Path

try:
    from ._lerobot_ipc_cpp import (
        Publisher,
        Subscriber,
        FrameMetadata,
        StreamMetrics,
        OverwritePolicy,
        SensorDataType,
        IPCException,
        SharedMemoryException,
        LockFreeBufferException,
        TimeoutException,
    )
except ImportError as e:
    raise ImportError(
        f"Failed to import C++ extension module '_lerobot_ipc_cpp'. Ensure the C++ package is compiled. Error: {e}"
    )

from .dataset import ZeroCopySensorDataset, MultiChannelStreamDataset
from .camera import CameraProducer
from .tactile import TactileProducer
from .telemetry import IPCHealthMonitor
from .utils import numpy_to_torch_zerocopy, verify_pointer_identity

__version__ = "0.1.0"
__all__ = [
    "Publisher",
    "Subscriber",
    "FrameMetadata",
    "StreamMetrics",
    "OverwritePolicy",
    "SensorDataType",
    "IPCException",
    "SharedMemoryException",
    "LockFreeBufferException",
    "TimeoutException",
    "ZeroCopySensorDataset",
    "MultiChannelStreamDataset",
    "CameraProducer",
    "TactileProducer",
    "IPCHealthMonitor",
    "numpy_to_torch_zerocopy",
    "verify_pointer_identity",
]
