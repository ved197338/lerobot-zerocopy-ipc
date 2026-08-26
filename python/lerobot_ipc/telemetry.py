import time
import sys
from typing import List, Dict
from ._lerobot_ipc_cpp import Subscriber, StreamMetrics

class IPCHealthMonitor:
    """
    Live IPC stream health monitor and real-time dashboard terminal reporter.
    """
    def __init__(self, channels: List[str]):
        self.channels = channels
        self.subscribers: Dict[str, Subscriber] = {}

    def connect(self):
        for ch in self.channels:
            try:
                self.subscribers[ch] = Subscriber(ch, timeout_ms=2000)
            except Exception as e:
                print(f"[Telemetry] Warning: could not connect to channel {ch}: {e}")

    def print_dashboard_snapshot(self):
        print("\n" + "=" * 70)
        print(" 🤖 LE ROBOT ZERO-COPY IPC HEALTH DASHBOARD")
        print("=" * 70)
        print(f"{'CHANNEL':<30} | {'FPS':<8} | {'MB/s':<8} | {'DROPPED':<8} | {'LATENCY (us)':<12}")
        print("-" * 70)

        for ch, sub in self.subscribers.items():
            metrics: StreamMetrics = sub.get_metrics()
            print(f"{ch:<30} | {metrics.fps:<8.1f} | {metrics.bandwidth_mbps:<8.2f} | {metrics.total_frames_dropped:<8} | {metrics.avg_latency_us:<12.2f}")
        print("=" * 70 + "\n")

    def run_monitor_loop(self, interval_sec: float = 1.0, max_iterations: int = 10):
        self.connect()
        for _ in range(max_iterations):
            self.print_dashboard_snapshot()
            time.sleep(interval_sec)
