import time
import threading
import numpy as np
from typing import Optional

from ._lerobot_ipc_cpp import Publisher, OverwritePolicy, SensorDataType

class CameraProducer:
    """
    Simulated raw camera driver producing high-resolution image frames (e.g. 4K@60fps or 1080p@60fps)
    directly into zero-copy POSIX shared memory.
    """
    def __init__(
        self,
        channel_name: str = "/lerobot_cam_front",
        width: int = 1920,
        height: int = 1080,
        channels: int = 3,
        fps: int = 60,
        num_slots: int = 8,
        policy: OverwritePolicy = OverwritePolicy.OVERWRITE_OLDEST,
    ):
        self.channel_name = channel_name
        self.width = width
        self.height = height
        self.channels = channels
        self.fps = fps
        self.frame_interval = 1.0 / fps
        self.publisher = Publisher(channel_name, num_slots, policy)
        self.running = False
        self.thread: Optional[threading.Thread] = None

    def start(self):
        self.running = True
        self.thread = threading.Thread(target=self._produce_loop, daemon=True)
        self.thread.start()

    def stop(self):
        self.running = False
        if self.thread and self.thread.is_alive():
            self.thread.join(timeout=2.0)

    def produce_single_frame(self, frame_id: int):
        buf = self.publisher.get_write_buffer(
            self.width, self.height, self.channels, SensorDataType.RGB_8U
        )
        
        # Populate synthetic test pattern (zero-copy write directly to shm pointer)
        buf.fill((frame_id % 255))
        
        timestamp_ns = time.time_ns()
        self.publisher.commit_write(buf.nbytes, timestamp_ns)

    def _produce_loop(self):
        frame_id = 0
        while self.running:
            start_t = time.perf_counter()
            
            try:
                self.produce_single_frame(frame_id)
                frame_id += 1
            except Exception as e:
                pass

            elapsed = time.perf_counter() - start_t
            sleep_time = self.frame_interval - elapsed
            if sleep_time > 0:
                time.sleep(sleep_time)
