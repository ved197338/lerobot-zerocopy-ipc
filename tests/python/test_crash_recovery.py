import time
import os
import multiprocessing
import lerobot_ipc

def _crashing_publisher_process(ch_name):
    pub = lerobot_ipc.Publisher(ch_name, num_slots=4)
    buf = pub.get_write_buffer(100, 100, 3)
    pub.commit_write(buf.nbytes, time.time_ns())
    # Simulate sudden process exit / crash
    os._exit(1)

def test_crash_recovery():
    ch_name = "/test_crash_ch"
    
    p = multiprocessing.Process(target=_crashing_publisher_process, args=(ch_name,))
    p.start()
    p.join()

    # Re-instantiating Publisher should unlink and clean up orphan segment without deadlock
    pub2 = lerobot_ipc.Publisher(ch_name, num_slots=4)
    assert pub2.num_slots() == 4
    print("Crash recovery RAII test passed!")

if __name__ == "__main__":
    test_crash_recovery()
