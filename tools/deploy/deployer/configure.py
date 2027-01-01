"""Generate a private PS2Deployer header inside the temporary source tree."""
from getpass import getpass
from ipaddress import IPv4Address
from pathlib import Path
import os
import sys


def literal(value):
    # Fixed-width octal escapes keep credentials out of compiler diagnostics
    # and handle quotes, backslashes and C preprocessor punctuation.
    if not 1 <= len(value) <= 255 or not value.isascii() or not value.isprintable():
        raise SystemExit("Expected 1–255 printable ASCII characters per SMB field")
    return '"' + "".join(f"\\{byte:03o}" for byte in value.encode("ascii")) + '"'


def main():
    ip, mask, gateway = Path(sys.argv[1]).read_text().split()
    port = int(os.getenv("SMB_PORT", "445"))
    if not 1 <= port <= 65535:
        raise SystemExit("Invalid SMB port")
    fields = {
        "PS2_IP_ADDRESS": str(IPv4Address(ip)),
        "PS2_NETMASK": str(IPv4Address(mask)),
        "PS2_GATEWAY": str(IPv4Address(gateway)),
        "SMB_SERVER": str(IPv4Address(sys.argv[2])),
        "SMB_SHARE": os.getenv("SMB_SHARE", "ps2engine"),
        "SMB_USER": os.getenv("SMB_USER", "ps2deploy"),
        "PFS_PARTITION": "hdd0:+DEVGAME",
        "CURRENT_DIR": "pfs0:/current",
        "LOG_DIR": "pfs0:/current/logs",
        "UPLOAD_DIR": "smb:/logs",
    }
    fields["SMB_PASSWORD"] = (getpass("SMB password: ") if sys.stdin.isatty()
                              else sys.stdin.readline().rstrip("\r\n"))
    header = f"#define SMB_PORT {port}\n"
    header += "".join(f"#define {name} {literal(value)}\n" for name, value in fields.items())
    Path("src/deployer_config.h").write_text(header)


if __name__ == "__main__":
    main()
