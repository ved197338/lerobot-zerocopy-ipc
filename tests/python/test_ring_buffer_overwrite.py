import time
import pytest
import lerobot_ipc

def test_ring_buffer_overwrite_policy():
    ch_name = "/test_overwrite_policy"
    # Small buffer with 2 slots
    pub = lerobot_ipc.Publisher(ch_name, num_slots=2, policy=lerobot_ipc.OverwritePolicy.OVERWRITE_OLDEST)
    sub = lerobot_ipc.Subscriber(ch_name, timeout_ms=1000)

    # Publish 5 frames fast without reading
    for i in range(5):
        buf = pub.get_write_buffer(100, 100, 3)
        buf.fill(i)
        pub.commit_write(buf.nbytes, time.time_ns())

    # Subscriber should catch up to the latest available frames without crashing
    frame = sub.acquire_frame(timeout_ms=1000)
    assert frame is not None
    meta = frame["metadata"]
    # Sequence id should be advanced
    assert meta.sequence_id >= 4
    sub.release_frame(meta.slot_index)
    print("Ring buffer overwrite policy test passed!")

if __name__ == "__main__":
    test_ring_buffer_overwrite_policy()
