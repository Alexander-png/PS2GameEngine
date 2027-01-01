"""Offline regression tests. No console or SDK needed."""
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

import ps2link


class SessionTest(unittest.TestCase):
    def setUp(self):
        work = tempfile.TemporaryDirectory()
        self.addCleanup(work.cleanup)
        self.root = Path(work.name)
        self.session = ps2link.Session("test", self.root)
        self.calls = []
        self.report = "SPU2 id=34 result=00005001\n"
        self.sdk = self.root / "sdk"
        irx = self.sdk / "iop/irx"
        irx.mkdir(parents=True)
        for name in ("iomanX.irx", "ps2atad.irx"):
            (irx / name).write_bytes(b"module")
        (self.sdk / "AUDIO.ELF").write_bytes(b"audio")
        (self.sdk / "game.elf").write_bytes(b"game")
        for p in (patch.dict("os.environ", PS2SDK=str(self.sdk)),
                  patch.object(ps2link, "AUDIO", self.sdk),
                  patch.object(ps2link, "wait_ready"),
                  patch.object(ps2link.time, "sleep"),
                  patch.object(ps2link.subprocess, "run"),
                  patch.object(self.session, "client", self.client)):
            p.start()
            self.addCleanup(p.stop)

    def client(self, command, *args, idle):
        self.calls.append((command, *args))
        if args:
            (self.root / args[0].removeprefix("host:")).read_bytes()
        if args == ("host:AUDIO.ELF",) and self.report:
            (self.root / "AUDIO.TXT").write_text(self.report)

    def test_driver_order(self):
        self.session.launch(self.sdk / "game.elf")
        self.assertEqual(self.calls, [("reset",), ("execiop", "host:iomanX.irx"),
                                     ("execiop", "host:ps2atad.irx"), ("execee", "host:BOOT.ELF")])

    def test_stop(self):
        self.session.stop()
        self.assertEqual(self.calls, [("reset",), ("execee", "host:AUDIO.ELF"), ("reset",)])

    def test_stop_releases_helper_on_missing_or_bad_readback(self):
        for report in (None, "SPU2 id=34 result=00005009", "FreeSD id=34 result=00005001"):
            with self.subTest(report=report):
                self.calls.clear()
                self.report = report
                with self.assertRaisesRegex(RuntimeError, "unverified"):
                    self.session.stop()
                self.assertEqual(self.calls[-1], ("reset",))

    def test_no_read_aborts_launch(self):
        with patch.object(self.session, "client") as client:
            with self.assertRaisesRegex(RuntimeError, "iomanX"):
                self.session.launch(self.sdk / "game.elf")
            self.assertEqual(client.call_count, 2)


if __name__ == "__main__":
    unittest.main()
