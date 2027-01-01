"""Offline checks for a first deployment and a failed incremental build."""
from pathlib import Path
import os
import shutil
import subprocess
import sys
import tempfile
import unittest

from verify_stage import verify

HERE = Path(__file__).resolve().parent


class StageTest(unittest.TestCase):
    def setUp(self):
        work = tempfile.TemporaryDirectory()
        self.addCleanup(work.cleanup)
        self.root = Path(work.name)
        self.share = self.root / "share"
        self.share.mkdir()
        self.dev = self.root / "DEV.ELF"
        self.dev.write_bytes(b"\x7fELFhost:PAD.BIN")
        for name in ("BOOT.ELF", "GAME.GMP", "snd.bnk", "test.vas", "LINKPACK.ELF", "IPCONFIG.DAT"):
            (self.share / name).write_bytes(b"\x7fELF")

    def manifest(self, *args):
        subprocess.run([sys.executable, HERE / "mkmanifest.py", self.share, *args], check=True)

    def test_initial_sync(self):
        self.manifest()
        with self.assertRaisesRegex(ValueError, "test.vas"):
            verify(self.share, self.dev)
        self.manifest("--all")
        self.assertEqual(verify(self.share, self.dev), 6)
        (self.share / "GAME.GMP").write_bytes(b"oops")
        with self.assertRaisesRegex(ValueError, "Stale"):
            verify(self.share, self.dev)

    def test_runner_separation(self):
        (self.share / "BOOT.ELF").write_bytes(self.dev.read_bytes())
        self.manifest("--all")
        with self.assertRaisesRegex(ValueError, "Wrong runner"):
            verify(self.share, self.dev)

    def test_private_deployer_configuration(self):
        src = self.root / "src"
        src.mkdir()
        config = self.share / "IPCONFIG.DAT"
        config.write_text("192.0.2.10 255.255.255.0 192.0.2.1\n")
        command = [sys.executable, HERE / "deployer/configure.py", config, "192.0.2.2"]
        for invalid in ("", "a" * 256, "bad\tfield"):
            result = subprocess.run(command, cwd=self.root, input=invalid, text=True,
                                    capture_output=True, env={})
            self.assertNotEqual(result.returncode, 0)
            self.assertFalse((src / "deployer_config.h").exists())
        result = subprocess.run(command, cwd=self.root, input='x"y\\z\n', text=True,
                                capture_output=True, env={"SMB_PORT": "1024"}, check=True)
        self.assertEqual(result.stdout + result.stderr, "")
        header = (src / "deployer_config.h").read_text()
        self.assertIn("#define SMB_PORT 1024", header)
        self.assertIn(r'#define SMB_PASSWORD "\170\042\171\134\172"', header)

    def test_failed_build_never_stages_old_binary(self):
        # Use a fake toolchain, never the developer's objects or live share.
        for path in ("tools/deploy", "tools/gmrun", "sdk", "bin", "gen"):
            (self.root / path).mkdir(parents=True)
        script = self.root / "tools/deploy/deploy_gmrun.sh"
        shutil.copy(HERE / script.name, script)
        (self.root / "sdk/env.sh").touch()
        (self.root / "gen/gm_tables.c").touch()
        make = self.root / "bin/make"
        make.write_text("#!/bin/sh\nexit 42\n")
        make.chmod(0o755)
        result = subprocess.run([script, "share/GAME.GMP", "gen", "share"], cwd=self.root,
                                env=dict(os.environ, PATH=f"{make.parent}:{os.environ['PATH']}"))
        self.assertEqual(result.returncode, 42)
        self.assertEqual((self.share / "BOOT.ELF").read_bytes(), b"\x7fELF")
