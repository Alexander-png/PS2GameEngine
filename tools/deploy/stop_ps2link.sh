#!/usr/bin/env bash
set -eu
here=$(cd "$(dirname "$0")" && pwd)
source "$here/../../sdk/env.sh"
exec python3 "$here/ps2link.py" stop "$@"
