"""Offline dev controls. Run with python3 tools/deploy/test_devlink.py."""
import struct
import tempfile
import threading
import time
import unittest
from pathlib import Path

import devlink


class DevTests(unittest.TestCase):
    def test_pad(self):
        self.assertEqual(devlink.buttons(["left", "CROSS", "l1"]), 0x501)
        for chord in (["select", "start"], ["invalid"], ["up", "down"], ["left", "right"]):
            with self.assertRaises(ValueError):
                devlink.buttons(chord)

    def test_png(self):
        raw = bytes([1, 2, 3, 0, 4, 5, 6, 128])
        png = devlink.png(raw, 2, 1)
        import zlib
        self.assertEqual(zlib.decompress(png[41:41 + int.from_bytes(png[33:37], 'big')]),
                         bytes([0, 1, 2, 3, 4, 5, 6]))
        with self.assertRaises(ValueError):
            devlink.png(raw[:-1], 2, 1)

    def test_command_ack(self):
        with tempfile.TemporaryDirectory() as d:
            root = Path(d)
            cmd = root / "PAD.BIN"
            cmd.touch()
            log = root / "LIVE.LOG"
            log.write_text("devlink id=00000001 ok stale\n")
            def console():
                for _ in range(100):
                    data = cmd.read_bytes()
                    if len(data) == 16:
                        seq, op, mask, frames = struct.unpack("<4I", data)
                        with log.open("a") as out:
                            out.write(f"devlink id={seq:08x} ok {op} {mask} {frames}\n")
                        return
                    time.sleep(.01)
            thread = threading.Thread(target=console)
            thread.start()
            self.assertIn("ok 1 4 2", devlink.request(root, 1, 4, 2, timeout=2))
            thread.join()
            with self.assertRaises(TimeoutError):
                devlink.request(root, 0, timeout=.1)


if __name__ == "__main__":
    unittest.main()
