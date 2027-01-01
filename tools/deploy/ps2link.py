"""Remote HDD game control for the packed LINK108 diagnostic loader."""
import argparse
import fcntl
import os
from pathlib import Path
import re
import shutil
import socket
import struct
import subprocess
import sys
import tempfile
import time

HERE = Path(__file__).resolve().parent
SHARE = Path("/srv/ps2engine")
AUDIO = HERE / "audio-reset"


def handshake(host):
    """LINKPACK opens LINK108.OK on each connection. Check both file requests."""
    with socket.create_connection((host, 18193), timeout=3) as sock, sock.makefile("rb") as stream:
        if stream.read(6) != struct.pack("!IH", 0xbabe0111, 266):
            raise RuntimeError("Missing LINKPACK open request")
        request = stream.read(260)
        if len(request) != 260 or request[4:].split(b"\0")[0] != b"LINK108.OK":
            raise RuntimeError("Unexpected PS2Link marker")
        sock.sendall(struct.pack("!IHi", 0xbabe0112, 10, 6))
        if stream.read(10) != struct.pack("!IHi", 0xbabe0121, 10, 6):
            raise RuntimeError("Missing LINKPACK close request")
        sock.sendall(struct.pack("!IHi", 0xbabe0122, 10, 0))


def wait_ready(host, attempts):
    for attempt in range(attempts):
        try:
            handshake(host)
            return
        except (OSError, RuntimeError) as error:
            if attempt + 1 == attempts:
                raise RuntimeError(f"No LINKPACK handshake at {host} ({error}). "
                                   "Check LINKPACK.ELF and the console address.") from error
            time.sleep(1)


class Session:
    def __init__(self, host, work):
        self.host = host
        self.work = work
        (work / "LINK108.OK").touch()

    def client(self, command, *args, idle=4):
        subprocess.run(["ps2client", "-h", self.host, "-t", str(idle), command, *args],
                       cwd=self.work, check=True, timeout=60)

    def reset(self):
        print("Resetting to PS2Link...", flush=True)
        self.client("reset", idle=2)
        time.sleep(5)
        wait_ready(self.host, 4)

    def send(self, name, command, idle):
        print(f"Sending {name}...", flush=True)
        path = self.work / name
        # ps2client can exit successfully after an idle timeout with no request.
        # Mark this private copy old enough for Linux relatime to record a read.
        os.utime(path, (1, path.stat().st_mtime))
        self.client(command, "host:" + name, idle=idle)
        if path.stat().st_atime == 1:
            raise RuntimeError(f"No read observed for {name}. Check PS2Link and host atime support.")

    def prepare(self, elf):
        irx = Path(os.environ["PS2SDK"]) / "iop/irx"
        for name in ("iomanX.irx", "ps2atad.irx"):
            shutil.copyfile(irx / name, self.work / name)
        shutil.copyfile(elf, self.work / "BOOT.ELF")
        self.reset()
        for name in ("iomanX.irx", "ps2atad.irx"):
            self.send(name, "execiop", 4)

    def launch(self, elf):
        self.prepare(elf)
        self.send("BOOT.ELF", "execee", 7)
        print("Console requested the game ELF. Check the TV for game startup.")

    def stop(self):
        subprocess.run(["make", "-s", "-C", AUDIO], check=True)
        shutil.copyfile(AUDIO / "AUDIO.ELF", self.work / "AUDIO.ELF")
        self.reset()
        try:
            self.send("AUDIO.ELF", "execee", 7)
            report = self.work / "AUDIO.TXT"
            result = report.read_text().strip() if report.exists() else "missing AUDIO.TXT"
            if not re.fullmatch(r"SPU2 id=\d+ result=00005001", result):
                raise RuntimeError(f"Audio reset unverified ({result})")
            print("SPU2 confirmed both cores muted.", flush=True)
        finally:
            # Release the helper's EE thread even if the status file was missing.
            self.reset()
        print("PS2Link ready. Console remains powered on.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    modes = parser.add_subparsers(dest="action", required=True)
    for action in ("run", "stop"):
        sub = modes.add_parser(action)
        sub.add_argument("--host", default=os.environ.get("PS2HOSTNAME"),
                         help="PS2 address (default PS2HOSTNAME or share IPCONFIG.DAT)")
        if action == "run":
            sub.add_argument("--dev", action="store_true", help="keep host: open for a DEVLINK=1 build")
            sub.add_argument("elf", type=Path, nargs="?", default=None,
                             help="HDD game executable (default BOOT.ELF, or DEV.ELF with --dev, on the share)")
    args = parser.parse_args()
    if not shutil.which("ps2client"):
        parser.error("ps2client is missing from PATH")
    host = args.host
    if not host:
        config = (SHARE / "IPCONFIG.DAT").read_text().split()
        if not config:
            parser.error("Empty IPCONFIG.DAT. Supply --host.")
        host = config[0]
    if args.action == "run":
        if args.elf is None:
            args.elf = SHARE / ("DEV.ELF" if args.dev else "BOOT.ELF")
        with args.elf.open("rb") as f:
            if f.read(4) != b"\x7fELF":
                parser.error(f"{args.elf} is not an ELF file")
            if args.dev and b"host:PAD.BIN" not in f.read():
                parser.error("--dev requires a DEVLINK=1 ELF")
    with Path(__file__).open("rb") as lock:
        try:
            fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except BlockingIOError:
            parser.error("Another PS2Link command is in progress")
        with tempfile.TemporaryDirectory(prefix="ps2link-") as directory:
            session = Session(host, Path(directory))
            print(f"Checking LINKPACK on {host}...", flush=True)
            wait_ready(host, 2)
            if args.action == "run" and args.dev:
                from devlink import serve
                session.prepare(args.elf)
                serve(session)
            elif args.action == "run":
                session.launch(args.elf)
            else:
                session.stop()


if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        sys.exit("PS2Link client interrupted. The console may still be running.")
    except (OSError, RuntimeError, subprocess.SubprocessError) as error:
        sys.exit(f"PS2Link failed: {error}")
