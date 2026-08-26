import time
import pytest
import numpy as np
import torch
import lerobot_ipc

def test_zero_copy_pointer_identity():
    ch_name = "/test_py_zerocopy_01"
    pub = lerobot_ipc.Publisher(ch_name, num_slots=4, policy=lerobot_ipc.OverwritePolicy.OVERWRITE_OLDEST)
    sub = lerobot_ipc.Subscriber(ch_name, timeout_ms=2000)

    width, height, channels = 1920, 1080, 3
    buf = pub.get_write_buffer(width, height, channels, lerobot_ipc.SensorDataType.RGB_8U)
    
    # Fill array with unique bytes
    buf[0, 0, 0] = 42
    buf[100, 200, 1] = 128
    pub.commit_write(buf.nbytes, time.time_ns())

    frame = sub.acquire_frame(timeout_ms=1000)
    assert frame is not None
    
    np_arr = frame["data"]
    print("DEBUG: np_arr shape=", np_arr.shape, "val=", np_arr[0, 0, 0])
    assert np_arr.shape == (1080, 1920, 3)
    assert np_arr[0, 0, 0] == 42
    assert np_arr[100, 200, 1] == 128

    # Convert to PyTorch Tensor
    tensor = lerobot_ipc.numpy_to_torch_zerocopy(np_arr)
    assert tensor.shape == (1080, 1920, 3)
    
    # Verify pointer identity (Zero-Copy O(1) assertion)
    assert lerobot_ipc.verify_pointer_identity(np_arr, tensor)
    
    sub.release_frame(frame["metadata"].slot_index)

if __name__ == "__main__":
    test_zero_copy_pointer_identity()
    print("Python zero-copy test passed!")
