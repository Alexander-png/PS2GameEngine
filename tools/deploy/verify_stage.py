"""Check a full HDD deployment before the first sync. No console access."""
import argparse
from pathlib import Path
import zlib


def verify(root, dev):
    entries = set()
    for line in (root / "manifest.txt").read_text().splitlines():
        name, size, crc = line.split("\t")
        path = Path(name)
        if path.is_absolute() or ".." in path.parts or path in entries:
            raise ValueError(f"Invalid or duplicate manifest entry: {name}")
        entries.add(path)
        file = root / path
        checksum = 0
        with file.open("rb") as stream:
            for block in iter(lambda: stream.read(1024 * 1024), b""):
                checksum = zlib.crc32(block, checksum)
        if file.stat().st_size != int(size) or f"{checksum:08X}" != crc:
            raise ValueError(f"Stale manifest entry: {name}")
    required = {Path(name) for name in ("BOOT.ELF", "GAME.GMP", "snd.bnk",
                                        "LINKPACK.ELF", "IPCONFIG.DAT")}
    required.update(p.relative_to(root) for p in root.rglob("*.vas") if p.is_file())
    missing = required - entries
    if missing:
        raise ValueError(f"Missing from first sync: {min(missing)} (use mkmanifest.py --all)")
    for file, development in ((root / "BOOT.ELF", False), (dev, True)):
        payload = file.read_bytes()
        if not payload.startswith(b"\x7fELF") or (b"host:PAD.BIN" in payload) != development:
            raise ValueError(f"Wrong runner type: {file}")
    return len(entries)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("share", type=Path)
    parser.add_argument("dev", type=Path)
    args = parser.parse_args()
    try:
        count = verify(args.share, args.dev)
    except (OSError, ValueError) as error:
        parser.error(str(error))
    print(f"Verified {count} manifest entries and both runner types.")
