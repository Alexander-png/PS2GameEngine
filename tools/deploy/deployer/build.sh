#!/usr/bin/env bash
# Build the HDD mirror and log uploader in an isolated checkout.
set -euo pipefail
umask 077
if [[ $# != 4 ]]; then
    echo "Usage: $0 <ps2-deployer checkout> <IPCONFIG.DAT> <SMB server IPv4> <private output ELF>" >&2
    exit 2
fi
base=$(cd "$(dirname "$0")" && pwd)
source "$base/../../../sdk/tools.lock"
export PS2DEV=${PS2DEV:-/usr/local/ps2dev}
export PS2SDK="$PS2DEV/ps2sdk"
export PATH="$PS2SDK/bin:$PS2DEV/bin:$PS2DEV/ee/bin:$PS2DEV/iop/bin:$PATH"
config=$(realpath "$2")
output=$(realpath -m "$4")
build=$(mktemp -d)
trap 'rm -rf -- "$build"' EXIT
git clone -q --no-hardlinks --local "$1" "$build"
cd "$build"
git checkout -q --detach "$DEPLOYER_REV"
git apply --unidiff-zero "$base/log-upload.patch"
python3 "$base/configure.py" "$config" "$3"
make
install -D -m 600 build/deployer.elf "$output"
