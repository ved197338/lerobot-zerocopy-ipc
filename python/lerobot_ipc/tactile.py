import time
import threading
import numpy as np
from typing import Optional

from ._lerobot_ipc_cpp import Publisher, OverwritePolicy, SensorDataType

class TactileProducer:
    """
    Simulated dense multi-channel tactile sensor array driver (e.g. GelSight / DIGIT / Weiss tactile sensors)
    operating at high frequency (1000 Hz) directly writing into POSIX shared memory.
    """
    def __init__(
        self,
        channel_name: str = "/lerobot_tactile_left",
        num_taxels_x: int = 16,
        num_taxels_y: int = 16,
        channels: int = 3,
        frequency_hz: int = 500,
        num_slots: int = 16,
        policy: OverwritePolicy = OverwritePolicy.OVERWRITE_OLDEST,
    ):
        self.channel_name = channel_name
        self.num_taxels_x = num_taxels_x
        self.num_taxels_y = num_taxels_y
        self.channels = channels
        self.frequency_hz = frequency_hz
        self.interval = 1.0 / frequency_hz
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

    def produce_single_sample(self, sample_id: int):
        buf = self.publisher.get_write_buffer(
            self.num_taxels_x, self.num_taxels_y, self.channels, SensorDataType.TACTILE_GRID_32F
        )
        
        # Populate synthetic pressure profile
        val = (sample_id % 100) / 100.0
        buf.fill(int(val * 255))
        
        timestamp_ns = time.time_ns()
        self.publisher.commit_write(buf.nbytes, timestamp_ns)

    def _produce_loop(self):
        sample_id = 0
        while self.running:
            start_t = time.perf_counter()
            try:
                self.produce_single_sample(sample_id)
                sample_id += 1
            except Exception:
                pass

            elapsed = time.perf_counter() - start_t
            sleep_t = self.interval - elapsed
            if sleep_t > 0:
                time.sleep(sleep_t)
