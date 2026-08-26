import numpy as np
import torch

def numpy_to_torch_zerocopy(np_array: np.ndarray) -> torch.Tensor:
    """
    Converts a NumPy array obtained from the zero-copy C++ IPC library directly
    into a PyTorch Tensor without copying underlying byte memory.
    """
    if not isinstance(np_array, np.ndarray):
        raise TypeError(f"Expected numpy.ndarray, got {type(np_array)}")
    
    tensor = torch.from_numpy(np_array)
    return tensor

def verify_pointer_identity(np_array: np.ndarray, tensor: torch.Tensor) -> bool:
    """
    Verifies that a NumPy array and PyTorch tensor point to the exact same memory address (O(1) zero-copy).
    """
    np_ptr = np_array.ctypes.data
    tensor_ptr = tensor.data_ptr()
    return np_ptr == tensor_ptr
