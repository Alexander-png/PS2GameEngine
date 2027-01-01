# Work environment

Start with [the clean checkout guide](quickstart.md). These are the host dependencies
and the alternatives for an existing PS2DEV installation.

## 1. Packages

```sh
sudo pacman -S --needed base-devel git curl tar gzip patch python python-pillow ffmpeg
# On the isolated SMB server
sudo pacman -S --needed samba
# Optional emulator and desktop tools
sudo pacman -S --needed pcsx2 python-evdev grim
```

[The Arch package lock](../sdk/arch-packages.lock) records the exact host package
versions for the clean build. Compare installed versions with
`pacman -Q $(cut -d' ' -f1 sdk/arch-packages.lock)` on Arch. The scripts do not
change host packages. Use Python 3.11+ with Pillow and the FFmpeg suite for conversion.

## 2. PS2 toolchain

```bash
sdk/fetch-tools.sh scratch/tools
export PS2DEV="$PWD/scratch/tools/ps2dev"
```

[tools.lock](../sdk/tools.lock) pins the Linux x86-64 PS2DEV 2.0.0 bundle by
SHA-256, including the EE and IOP compilers, full network SDK, ps2client and
ps2-packer. It also pins [PS2Link](https://github.com/ps2dev/ps2link) and
[PS2Deployer](https://github.com/Alexander-png/ps2-deployer). The installer
requires a new destination. Pass a cached archive as a second argument to
skip the bundle download. Both Git repositories are still fetched.

A complete system toolchain at `/usr/local/ps2dev` works without the export.
If using that option, supply local clones containing the pinned commits to the
two loader build scripts. Keep PS2DEV and the repository in paths without spaces.
The engine uses raw GIF packets and libdraw. It has no gsKit dependency.

## 3. The pinned SDK

```sh
sdk/setup.sh        # clones ps2dev/ps2sdk at the pinned commit into sdk/src and applies sdk/patches/*.patch
sdk/build.sh        # builds and installs to sdk/ps2sdk
. sdk/env.sh        # in every new shell: PS2DEV, PS2SDK, PATH
```

`sdk/UPSTREAM.md` lists what we changed against upstream and why (no network stack, installs kept
out of the system toolchain). If you change the SDK, regenerate the patches from a clean upstream checkout and keep
that list current.

## 4. Games

Put your own copies under `games/<name>/` (git-ignored). The converter reads `data.win` and the external audio files.
Note: `games/` and `converter/out/` are in `.gitignore`; never force-add anything from them.

## 5. Host check

```sh
GFX=1 tools/gmltest/build.sh converter/out/gen_undertale build-host    # needs a converted game, see converter.md
```

## 6. Optional: PCSX2

PCSX2 is good for quick checks of graphics and logic but **real hardware is the reference** (several bugs only showed
on the console, see hardware-notes.md). `tools/vpad/vpad.py` creates a uinput gamepad (`daemon` + `send "tap cross"`);
`tools/vpad/shot.sh` crops a Wayland screenshot of the emulator window (edit the region for your layout).
