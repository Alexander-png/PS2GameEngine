# Real hardware loop

This workflow has been tested on PS2 FAT models SCPH-39004 and SCPH-39008 with a network adapter and HDD.
The console fetches `BOOT.ELF`, `GAME.GMP` and music files from an SMB share on
the development machine ([smb-share.md](smb-share.md)) with **PS2Deployer**, stores them on the HDD
(`hdd0:+DEVGAME:/current`) and runs them. Logs are written to the HDD and uploaded back on the next deployer run.

For a first installation follow the [quick start](quickstart.md), including the full music manifest.

## One iteration

1. On the PC, from the repository root:
   ```sh
   (setsid nohup tools/deploy/deploy_gmrun.sh converter/out/undertale.gmpk converter/out/gen_undertale > /tmp/dep.log 2>&1 &)
   ```
   It builds gmrun (about 40 s incremental), strips the ELF and stages `BOOT.ELF`, `GAME.GMP`, `manifest.txt` in
   `/srv/ps2engine` (`mkmanifest.py` lists the files and sizes; it skips `*.vas` unless `--all`, so the music is only
   re-sent when it changes). Check `/tmp/dep.log` for `error|undefined`.
   `EXTRA_FLAGS` passes defines, e.g. `EXTRA_FLAGS="-DSTART_ROOM=6 -DOVERLAY_ON"`.
2. On the PS2: run **PS2Deployer**. It mirrors the manifest into `hdd0:+DEVGAME:/current` (only changed files are transferred).
3. Launch `current/BOOT.ELF` from the HDD launcher, play, then press SELECT+START to flush the log and quit.
4. Run **PS2Deployer** again: it first uploads the logs to `/srv/ps2engine/logs/` (one `gmrun-rNNN.txt` per run when the clock is unavailable, renamed `.sent` on the console), then verifies files.
5. Read the log on the PC (`grep -a "fps\|draw-prof\|unsupported" /srv/ps2engine/logs/<file>`).

Tip: the serial shell tool times out around 60 s, so run the deploy detached as shown and poll.

For PCSX2 disc tests, gmrun, vidtest and mpegtest use disc I/O when launched from `cdrom0:`, even in HDD builds.

## Remote HDD iteration with PS2Link

First deploy matching assets to the HDD with PS2Deployer. Launch the packed
`LINKPACK.ELF` on the console. These scripts require its `LINK108.OK` open/close
handshake. A stock loader without that extension will fail the preflight check.
With the shortcut shown on the ready screen, hold **L1 + R1 + Start + Select**
on controller 1 for about a second to return to the PS2 Browser. Release the
buttons first if they were held at startup or when reconnecting the pad.
The shortcut is inactive during gameplay. Use `stop_ps2link.sh` to return to
the loader first.

Close any separate `ps2client listen` session first. The scripts use the project's
pinned SDK, Bash, Python 3, make and an installed `ps2client`.

```sh
./tools/deploy/run_ps2link.sh                 # /srv/ps2engine/BOOT.ELF
./tools/deploy/stop_ps2link.sh                # stop, silence both cores, return to loader
./tools/deploy/run_ps2link.sh path/to/BOOT.ELF
```

Both commands accept `--host ADDRESS` and otherwise use `PS2HOSTNAME` or the first
field of `/srv/ps2engine/IPCONFIG.DAT`. The scripts source `sdk/env.sh` themselves.
Run one command at a time. Launch resets the current program, sends `iomanX.irx`
and `ps2atad.irx`, then sends the HDD build. It checks for file reads in a
temporary directory (use a filesystem with atime or relatime) and exits after
the transfer. Confirm gameplay on the TV. No background client is required.
Use PS2Deployer again when the game pack changes or to collect logs.

Remote stop is a forced reset. Avoid it during saves and use the in-game quit
sequence first if you need to flush logs. Stop builds the audio helper before
resetting the game, runs it, checks the SPU2 reply, then resets again to release
the helper. Failure to confirm mute or reconnect returns a nonzero exit code.
A hung loader may require manually restarting LINKPACK on the PS2.

### Build LINKPACK

Use a local [PS2Link checkout](https://github.com/ps2dev/ps2link) with tags and a full PS2DEV installation
including the network modules and ps2-packer. The standalone loader uses the upstream PS2Link license.
The build script checks out revision `22c08eb` in a temporary clone, applies the loader patch,
tests the shortcut and checks the exit path in the linker map. It leaves the source checkout untouched.

```sh
tools/deploy/linkpack/build.sh /path/to/ps2link /srv/ps2engine/IPCONFIG.DAT scratch/linkpack
install -m 755 scratch/linkpack/LINKPACK.ELF /srv/ps2engine/LINKPACK.ELF
python3 tools/deploy/mkmanifest.py /srv/ps2engine
```

Use a local `IPCONFIG.DAT` containing the console address, netmask and gateway separated by spaces.
The loader embeds these values as a fallback if it cannot read the file at startup. Keep the file and
resulting binaries private. Retain the matching `LINKRAW.ELF` and `ps2link.map` for diagnosing exceptions.
Sync with PS2Deployer and start the packed ELF on the console.

### Live development interface

Use this on a trusted LAN with LINKPACK running and matching game assets already installed on the HDD.
The normal launcher exits after transfer. Development mode keeps one `ps2client` connected and streams
logs to the launch terminal. The game also keeps its normal HDD logging.

From the project root, build a stripped development runner with the matching generated game directory.
If switching games, clean the previous generated objects first as described in the build instructions.

```sh
. sdk/env.sh
make -C tools/gmrun DEVLINK=1 GEN="$PWD/converter/out/gen_undertale"
./tools/deploy/run_ps2link.sh --dev tools/gmrun/DEV.ELF
```

With no path, `--dev` uses `/srv/ps2engine/DEV.ELF`. The ordinary command still uses `BOOT.ELF`.
Launch the development ELF through this script so the host files are available. Wait for the game logs,
then use a second terminal in the same project checkout.

```sh
python3 tools/deploy/devlink.py status
python3 tools/deploy/devlink.py press select --frames 2
python3 tools/deploy/devlink.py press right cross --frames 30
python3 tools/deploy/devlink.py release
python3 tools/deploy/devlink.py shot scratch/screen.png
python3 tools/deploy/devlink.py detach
```

- `status` reports frame, room, remote and physical button masks, remaining hold time in game steps and dropped live log lines.
- `press` replaces the remote state for 1–300 steps (default 3). Buttons are cross, circle, square, triangle, start, select,
  up, down, left, right, l1 and r1. The physical controller still works. Only physical SELECT+START quits.
  Commands are checked every third step. Acknowledgement means accepted, so allow a few steps before capturing the result.
- `shot` reads the last completed 640×480 GS framebuffer in eight-row strips. The game pauses during transfer.
  The host checks the byte count and saves a PNG (default `scratch/ps2link/frame.png`). Use the normal runner for timing comparisons.
- `detach` releases remote input, ends the host connection and leaves gameplay running. Wait for the launcher to exit
  before using `./tools/deploy/stop_ps2link.sh`. Use physical SELECT+START before a reset when pending HDD logs matter.
  The latest streamed session is saved to `scratch/ps2link/last.log`. A timeout means the result is unknown.
  If the console hangs, interrupt the host client before running the stop script.

Run the offline tests with `python3 -m unittest discover -s tools/deploy -p 'test_*.py'`.

## Two-video playback with sound

Build with `. sdk/env.sh && make -C tools/vidtest`. Strip `tools/vidtest/vidtest.elf` to `VIDTEST.ELF`
beside the game’s `BOOT.ELF`. Copy the converted Chapter 3 and Chapter 5 files alongside it as
`CH3EN.M2V`, `CH3EN.VAS`, `CH3EN.VNF` and the matching `CH5EN` files. The VNF files are the converter’s
`.vinfo` files. Keep the uppercase audio extensions so the manifest includes them when it skips lowercase music streams.

Regenerate the manifest with `python3 tools/deploy/mkmanifest.py /srv/ps2engine`, run PS2Deployer and launch
`current/VIDTEST.ELF` from the HDD launcher. The player runs both clips in order, then displays frame counts,
audio blocks played, underruns and errors. The separate `mpegtest` program exercises the decoder with synthetic streams.

## PS2Deployer

Build [PS2Deployer](https://github.com/Alexander-png/ps2-deployer) with the
[standalone installer procedure](quickstart.md#3-build-the-loader-and-the-console-installer).
The wrapper uses the full SDK, checks out the pinned commit in a temporary directory
and applies `tools/deploy/deployer/log-upload.patch`. The unmodified upstream revision
does not upload our logs. The uploader handles up to 64 text logs per run and renames
each successfully uploaded local file with a `.sent` suffix.

The deployer embeds the SMB password and network settings. Store it privately outside
the share and rebuild it when these change. Rebuild LINKPACK if the console IP changes.

## Reading logs

- The HDD build embeds `englog.irx` inside `BOOT.ELF`. After the startup write, the EE sends buffered lines to the IOP every five seconds when there is data, or at 6 KiB. The IOP appends and closes each chunk at a lower priority than audio. Game saves still write immediately.
- Look for `englog: async` at startup. The exit summary counts completed chunks, errors and overflows before the final flush. If the second 8 KiB buffer fills during a write, later lines can be dropped and the chunk is marked truncated. A reset can lose outstanding data.
- If the service fails to load or bind, `exit-only logging` indicates that the runner keeps only one 8 KiB buffer and saves it at normal exit. Disc boots do not load the HDD logger.
- Room summaries include FPS, step, draw and GS wait times. The first 40 slow frames are logged separately.
- For detailed five-second timing and `draw-prof` entries, build with `EXTRA_FLAGS="-DGM_PROFILE"` through the deploy script. The HDD logger drains these windows in the background. Normal builds boot directly from the saved checkpoint. The [optional battle replay](hardware-notes.md#omega-flowey-replay-profiling-r109) uses separate binaries.
- `unsupported ...` / `unimplemented ...`: a GML function the runtime lacks.
- SELECT toggles an on-screen overlay (needs `-DOVERLAY_ON` at build time to start enabled).
