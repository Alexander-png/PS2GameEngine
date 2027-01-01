"""Control a running PS2Link development build without a second ps2client."""
import argparse
import fcntl
import os
from pathlib import Path
import struct
import subprocess
import sys
import time
import zlib

ROOT = Path(__file__).resolve().parents[2] / "scratch" / "ps2link"
KEYS = "cross circle square triangle start select up down left right l1 r1".split()


def buttons(names):
    bits = 0
    for name in names:
        if name.lower() not in KEYS:
            raise ValueError(f"Unknown button {name}. Choose from {' '.join(KEYS)}")
        bits |= 1 << KEYS.index(name.lower())
    if any(bits & pair == pair for pair in (0x30, 0xc0, 0x300)):
        raise ValueError("Invalid chord (opposite directions or start + select)")
    return bits


def png(raw, width=640, height=480):
    if len(raw) != width * height * 4:
        raise ValueError(f"Incomplete GS capture ({len(raw)} bytes)")

    def chunk(tag, data):
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data))

    # The GS framebuffer alpha channel is not display opacity.
    rgb = bytearray(width * height * 3)
    for k in range(3):
        rgb[k::3] = raw[k::4]
    stride = width * 3
    rows = b"".join(b"\0" + rgb[i:i+stride] for i in range(0, len(rgb), stride))
    header = struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header)
            + chunk(b"IDAT", zlib.compress(rows)) + chunk(b"IEND", b""))


def request(work, op, mask=0, frames=0, timeout=15, output=None):
    with (work / "PAD.BIN").open("ab", buffering=0) as cmd:
        fcntl.flock(cmd, fcntl.LOCK_EX)
        seq = cmd.seek(0, os.SEEK_END) // 16 + 1
        with (work / "LIVE.LOG").open("rb") as log:
            log.seek(0, os.SEEK_END)
            if cmd.write(struct.pack("<4I", seq, op, mask, frames)) != 16:
                raise OSError("Short command write")
            deadline = time.monotonic() + timeout
            pending = b""
            while time.monotonic() < deadline:
                pending += log.read()
                while b"\n" in pending:
                    line, pending = pending.split(b"\n", 1)
                    if line.startswith(f"devlink id={seq:08x} ".encode()):
                        reply = line.decode(errors="replace")
                        if not reply.startswith(f"devlink id={seq:08x} ok "):
                            raise RuntimeError(reply)
                        if output is not None:
                            output.write_bytes(png((work / "FRAME.RGBA").read_bytes()))
                        return reply
                time.sleep(.025)
    raise TimeoutError("No console acknowledgement. Check the development launch terminal.")


def serve(session):
    ROOT.mkdir(mode=0o700, parents=True, exist_ok=True)
    active = ROOT / "current"
    (session.work / "PAD.BIN").touch()
    (session.work / "LIVE.LOG").touch()
    active.unlink(missing_ok=True)
    print("Sending development ELF. Waiting for live logs...", flush=True)
    try:
        with subprocess.Popen(["ps2client", "-h", session.host, "-t", "30", "execee",
                               "host:BOOT.ELF"], cwd=session.work) as client:
            try:
                with (session.work / "LIVE.LOG").open("rb") as log:
                    tail = b""
                    while client.poll() is None:
                        data = log.read()
                        if data:
                            if not tail:
                                active.symlink_to(session.work)
                            tail = (tail + data)[-64:]
                            sys.stdout.buffer.write(data)
                            sys.stdout.buffer.flush()
                            if tail.endswith(b"devlink closed\n"):
                                time.sleep(.3)  # let the host: close reply and CLI acknowledgement finish
                                return
                        time.sleep(.1)
                raise RuntimeError("PS2Link client exited before the game closed the development session")
            finally:
                if client.poll() is None:
                    client.terminate()
    finally:
        active.unlink(missing_ok=True)
        (ROOT / "last.log").write_bytes((session.work / "LIVE.LOG").read_bytes())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    modes = parser.add_subparsers(dest="action", required=True)
    modes.add_parser("status")
    modes.add_parser("release")
    modes.add_parser("detach")
    pad = modes.add_parser("press")
    pad.add_argument("buttons", nargs="+", help=" ".join(KEYS))
    pad.add_argument("--frames", type=int, default=3)
    shot = modes.add_parser("shot")
    shot.add_argument("output", nargs="?", type=Path, default=ROOT / "frame.png")
    args = parser.parse_args()
    if not (ROOT / "current").is_dir():
        parser.error("No live development session. Launch with run_ps2link.sh --dev and wait for game logs.")
    work = (ROOT / "current").resolve(strict=True)
    if args.action == "press":
        if not 1 <= args.frames <= 300:
            parser.error("--frames must be between 1 and 300")
        print(request(work, 1, buttons(args.buttons), args.frames))
    elif args.action == "shot":
        print(request(work, 2, output=args.output))
        print(args.output)
    else:
        print(request(work, {"status": 0, "release": 1, "detach": 3}[args.action]))


if __name__ == "__main__":
    try:
        main()
    except (OSError, RuntimeError, ValueError) as error:
        sys.exit(f"Devlink failed: {error}")
