# Real hardware loop

This workflow has been tested on PS2 FAT models SCPH-39004 and SCPH-39008 with a network adapter and HDD.
The console fetches `BOOT.ELF`, `GAME.GMP` and music files from an SMB share on
the development machine ([smb-share.md](smb-share.md)) with **PS2Deployer**, stores them on the HDD
(`hdd0:+DEVGAME:/current`) and runs them. Logs are written to the HDD and uploaded back on the next deployer run.

## One iteration

1. On the PC, from the repository root:
   ```sh
   (setsid nohup sh tools/deploy/deploy_gmrun.sh converter/out/undertale.gmpk converter/out/gen_undertale > /tmp/dep.log 2>&1 &)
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

## Two-video playback with sound

Build with `. sdk/env.sh && make -C tools/vidtest`. Strip `tools/vidtest/vidtest.elf` to `VIDTEST.ELF`
beside the game’s `BOOT.ELF`. Copy the converted Chapter 3 and Chapter 5 files alongside it as
`CH3EN.M2V`, `CH3EN.VAS`, `CH3EN.VNF` and the matching `CH5EN` files. The VNF files are the converter’s
`.vinfo` files. Keep the uppercase audio extensions so the manifest includes them when it skips lowercase music streams.

Regenerate the manifest with `python3 tools/deploy/mkmanifest.py /srv/ps2engine`, run PS2Deployer and launch
`current/VIDTEST.ELF` from the HDD launcher. The player runs both clips in order, then displays frame counts,
audio blocks played, underruns and errors. The separate `mpegtest` program exercises the decoder with synthetic streams.

## PS2Deployer

A separate project (not part of this repository yet): a small PS2 program that talks SMB to the share and syncs the files.
It is built with the **system** ps2sdk, because the vendored SDK has no network modules:

```sh
make BUILD=build-engine SHARE=ps2engine SERVER=<ip of the dev machine>
```

The server address, share name and credentials are compile-time macros. The share user is `ps2deploy`; its password
is not in this repository. Put the VM on a **bridged** network adapter, otherwise the console cannot reach it.

## Reading logs

- The HDD build embeds `englog.irx` inside `BOOT.ELF`. After the startup write, the EE sends buffered lines to the IOP every five seconds when there is data, or at 6 KiB. The IOP appends and closes each chunk at a lower priority than audio. Game saves still write immediately.
- Look for `englog: async` at startup. The exit summary counts completed chunks, errors and overflows before the final flush. If the second 8 KiB buffer fills during a write, later lines can be dropped and the chunk is marked truncated. A reset can lose outstanding data.
- If the service fails to load or bind, `exit-only logging` indicates that the runner keeps only one 8 KiB buffer and saves it at normal exit. Disc boots do not load the HDD logger.
- Room summaries include FPS, step, draw and GS wait times. The first 40 slow frames are logged separately.
- For detailed five-second timing and `draw-prof` entries, build with `EXTRA_FLAGS="-DGM_PROFILE"` through the deploy script. Profiling also buffers its output until exit.
- `unsupported ...` / `unimplemented ...`: a GML function the runtime lacks.
- SELECT toggles an on-screen overlay (needs `-DOVERLAY_ON` at build time to start enabled).
