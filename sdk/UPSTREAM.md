# Vendored ps2sdk

The engine pins [ps2dev/ps2sdk](https://github.com/ps2dev/ps2sdk/commit/88b94d2e9f33ac94eaa78cff827dcd7b7502bb8c)
at 88b94d2e9f33ac94eaa78cff827dcd7b7502bb8c (v2.0.0-275, 2026-12-27). Keep the AFL-3.0 license in sdk/src/LICENSE.

`sdk/setup.sh` checks out the pinned source into the ignored `sdk/src` directory and applies `sdk/patches/*.patch`.
`sdk/build.sh` installs to `sdk/ps2sdk` and uses the cross compilers from `$PS2DEV` (default `/usr/local/ps2dev`).
Set `PS2SDK_SOURCE` to a local clone containing the pinned revision to avoid fetching the source again.
The [toolchain lock](tools.lock) separately pins the full SDK bundle used by LINKPACK and PS2Deployer.
It defaults to a serial build because parallel recursive makes can overwrite EE kernel objects during linking.

## Engine changes

- Omit the network stack, HTTP, netfs, bdmfs_fatfs and external dependencies. Skip the lwIP and FatFs downloads.
- Install EE and IOP startup objects and CMake files inside the local SDK. Link EE programs with the local startup object.

## MPEG regression test

Upstream commit `10c8b450` includes the D3/D4 QWC fix for pictures larger than 1023 macroblocks.
Only `tools/mpegtest/build_orig_lib.sh` reverses that fix, in a temporary copy for the pre-fix comparison.
