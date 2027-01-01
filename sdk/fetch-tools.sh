#!/usr/bin/env bash
# Install into an unused directory, never over a system toolchain.
set -euo pipefail
source "$(dirname "$0")/tools.lock"
dest=$(realpath -m "${1:?usage: fetch-tools.sh <new directory> [cached archive]}")
[[ $(uname -sm) == 'Linux x86_64' ]] || { echo 'Expected Linux x86-64' >&2; exit 1; }
[[ ! -e $dest ]] || { echo "Destination already exists: $dest" >&2; exit 1; }
mkdir -p "$(dirname "$dest")"
tmp=$(mktemp -d "$dest.tmp.XXXXXXXX")
trap 'rm -rf -- "$tmp"' EXIT
archive=${2:-"$tmp/ps2dev.tar.gz"}
if [[ $# == 1 ]]; then
    curl -fsSL --retry 2 "$PS2DEV_URL" -o "$archive"
fi
echo "$PS2DEV_SHA256  $archive" | sha256sum -c -
mkdir "$tmp/tools"
tar -xzf "$archive" -C "$tmp/tools"
for tool in ee/bin/mips64r5900el-ps2-elf-gcc iop/bin/mipsel-none-elf-gcc bin/ps2client bin/ps2-packer ps2sdk/bin/bin2c; do
    test -x "$tmp/tools/ps2dev/$tool"
done
fetch_source() {
    git clone -q "https://github.com/$1.git" "$tmp/tools/$2"
    git -C "$tmp/tools/$2" checkout -q --detach "$3"
}
fetch_source ps2dev/ps2link ps2link "$PS2LINK_REV"
fetch_source Alexander-png/ps2-deployer ps2-deployer "$DEPLOYER_REV"
mv -T "$tmp/tools" "$dest"
printf 'Installed in %s\n' "$dest"
