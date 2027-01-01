#!/usr/bin/env bash
# Build the standalone PS2Link loader with a full PS2DEV installation.
set -euo pipefail
if [[ $# != 3 ]]; then
    echo "Usage: $0 <ps2link checkout> <IPCONFIG.DAT> <output directory>" >&2
    exit 2
fi
base=$(cd "$(dirname "$0")" && pwd)
source "$base/../../../sdk/tools.lock"
source_dir=$(realpath "$1")
config=$(realpath "$2")
out=$(realpath -m "$3")
export PS2DEV=${PS2DEV:-/usr/local/ps2dev}
export PS2SDK="$PS2DEV/ps2sdk"
export PATH="$PS2SDK/bin:$PS2DEV/bin:$PS2DEV/ee/bin:$PS2DEV/iop/bin:$PATH"
build=$(mktemp -d)
trap 'rm -rf -- "$build"' EXIT
git clone -q --no-hardlinks --local "$source_dir" "$build"
cd "$build"
git checkout -q --detach "$PS2LINK_REV"
git apply --unidiff-zero "$base/loader.patch"

# Some launchers cannot open IPCONFIG.DAT. Embed the same fallback locally.
python3 - "$config" <<'PY'
from ipaddress import IPv4Address
from pathlib import Path
import re
import sys

ip, mask, gateway = Path(sys.argv[1]).read_text().split()
header = Path("include/globals.h")
text = header.read_text()
for key, value in (("IP", ip), ("NETMASK", mask), ("GW", gateway)):
    pattern = rf'^(#define DEFAULT_{key}\s+)"[^"]+"'
    text, count = re.subn(pattern, rf'\g<1>"{IPv4Address(value)}"', text, flags=re.M)
    if count != 1:
        raise SystemExit(f"Cannot set DEFAULT_{key}")
header.write_text(text)
PY
cc -Wall -Werror -Iee -I"$PS2SDK/ee/include" -I"$PS2SDK/common/include" "$base/test-browser.c" -o test-browser
./test-browser
make ee/ps2link.elf APP_VERSION=latest
# Exit by returning from main. Do not reintroduce either OSD launcher.
if grep -Eq '[[:space:]](SetArg|_kExecArg|_?ExecOSD)$' ee/ps2link.map ||
   ! grep -Eq '[[:space:]]KExit$' ee/ps2link.map; then
    echo "Expected normal process exit without ExecOSD or argument staging" >&2
    exit 1
fi
cd "$PS2DEV/share/ps2-packer/module"
ps2-packer -s "$PS2DEV/share/ps2-packer/stub/lzma-1d00-stub" "$build/ee/ps2link.elf" "$build/bin/PS2LINK.ELF"
mkdir -p "$out"
install -m644 "$build/ee/ps2link.map" "$out/ps2link.map"
install -m755 "$build/ee/ps2link.elf" "$out/LINKRAW.ELF"
install -m755 "$build/bin/PS2LINK.ELF" "$out/LINKPACK.ELF"
