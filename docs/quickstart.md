# From a clean checkout to a PS2 HDD

This is the Linux x86-64 path for the tested Undertale v1.0u3 workflow. Use Bash
at the repository root, a checkout path without spaces and a game directory
containing your own `data.win` and external audio. Game paths can contain spaces.
No other engine checkout, private build output or agent memory is required.

## 1. Install the tools

On Arch Linux install `base-devel git curl tar gzip patch python python-pillow ffmpeg`.
The converter calls both `ffmpeg` and `ffprobe`. Install Samba only on the machine
serving the console. See [setup](setup.md) for the tested versions and alternatives.

```bash
git clone https://github.com/Alexander-png/PS2GameEngine.git
cd PS2GameEngine
sdk/fetch-tools.sh scratch/tools
export PS2DEV="$PWD/scratch/tools/ps2dev"
sdk/setup.sh
sdk/build.sh
source sdk/env.sh
python3 -m unittest discover -s tools/deploy -p 'test_*.py'
```

Run the tool installer and both SDK build steps once. Repeat the export and `source` in
every new shell. The SDK builds serially. Keep the two SDKs separate. The game
uses the patched SDK in `sdk/ps2sdk`. PS2Deployer and LINKPACK use the full SDK
in `$PS2DEV/ps2sdk` for networking. The wrappers select the correct one.

## 2. Convert, check and stage locally

Use an empty staging directory. Everything under it can be mirrored to the PS2.
Keep passwords, deployer binaries and private files elsewhere. The following
commands work without a console. Replace the game path with your local directory.

```bash
game="$PWD/games/UnderTale"
stage="$PWD/scratch/stage"
converter/build_game.sh undertale "$game" "$stage"
gen="$PWD/converter/out/gen_undertale"
pack="$PWD/converter/out/undertale.gmpk"
GFX=1 tools/gmltest/build.sh "$gen" scratch/host
scratch/host/gmltest 8 "pack=$pack" run=SCR_GAMESTART room=0 step=3
tools/deploy/deploy_gmrun.sh "$pack" "$gen" "$stage"
make -C tools/gmrun DEVLINK=1 GEN="$gen"
make -C tools/deploy/audio-reset
```

The pack should open and the host should print object and instance information.
The production and development runners share generated objects. Start with a
fresh checkout or clean them before switching games. The HDD sound server and
asynchronous logger build automatically. See [building](building.md).

## 3. Build the loader and the console installer

Create `$stage/IPCONFIG.DAT` with three whitespace-separated IPv4 values on one
line. Put the console address first, then the netmask and gateway. Use a static console
address and a separate fixed address for the development machine. For a build
test without a network, use the documentation addresses below and a dummy
password. Replace them and rebuild both programs before hardware use.
The `printf` example overwrites the staged config. Skip it if the file is already configured.

```bash
printf '%s\n' '192.0.2.10 255.255.255.0 192.0.2.1' > "$stage/IPCONFIG.DAT"
server=192.0.2.2
tools/deploy/linkpack/build.sh scratch/tools/ps2link "$stage/IPCONFIG.DAT" scratch/linkpack
install -m 755 scratch/linkpack/LINKPACK.ELF "$stage/"
tools/deploy/deployer/build.sh scratch/tools/ps2-deployer "$stage/IPCONFIG.DAT" "$server" scratch/private/deployer.elf
python3 tools/deploy/mkmanifest.py "$stage" --all
python3 tools/deploy/verify_stage.py "$stage" tools/gmrun/DEV.ELF
```

Run the last two commands again after any change to the staged files, including
a replacement loader. Once the full sync succeeds, use the smaller incremental
manifest described in [deployment](deploy.md).

The deployer prompts for the dedicated Samba password or reads one line from
standard input. Defaults are share `ps2engine`, user `ps2deploy` and TCP port
445. Set `SMB_SHARE`, `SMB_USER` or `SMB_PORT` before building if needed.
The build applies the project's log uploader to pinned PS2Deployer sources.
It creates a temporary configuration header and a **credential-bearing ELF**.
Keep that ELF private, including on removable media. Never put it in the share.
Keep the matching LINKPACK map and raw ELF for exception analysis.

Use `--all` for first installation and after any music change. A normal manifest
skips lowercase `.vas` streams to reduce verification time. The stage checker
validates first-sync entries, sizes, CRCs and the distinction between the two runners.

## 4. Install on the console

1. Use a PS2 with a network adapter, a prepared HDD, an existing PFS partition
   named `+DEVGAME` and a homebrew ELF launcher. Create the partition with an
   HDD manager if needed. Allow space for the staged files, saves and logs.
   Back up existing data before partition changes. PS2Deployer mounts this
   partition and creates `current` there.
2. Configure [the isolated SMB share](smb-share.md) and its writable `logs/`
   directory. Use the same user, port, share and server address as the deployer.
   Check the configuration with `testparm -s`. For an existing installation
   check that staging will not replace another game or its saves.
3. Copy the staged files and manifest to the share. For a new empty share use
   `cp -R "$stage/." /srv/ps2engine/`. Keep its `logs/` directory and permissions.
   For an existing share regenerate its manifest with
   `python3 tools/deploy/mkmanifest.py /srv/ps2engine --all` after copying.
4. Copy `scratch/private/deployer.elf` to a trusted USB drive. Start it with the
   console's ELF launcher, for example from `mass:/deployer.elf`. Wait for the
   manifest copy to finish successfully. Launch `current/BOOT.ELF` from the
   `+DEVGAME` partition. Verify the intro, controller and sound on the TV.
5. Press physical SELECT+START to quit and flush the log. Run PS2Deployer again
   to upload logs to `/srv/ps2engine/logs/`. Inspect the newest `gmrun-rNNN.txt`.
   Rebuild and repeat the sync whenever the pack or audio assets change.

## 5. Optional live development

Start `current/LINKPACK.ELF` instead of the game. With the matching HDD assets
installed, run `tools/deploy/run_ps2link.sh --dev tools/gmrun/DEV.ELF`.
In another shell run `python3 tools/deploy/devlink.py status`, then
`python3 tools/deploy/devlink.py shot`. See [the full command list](deploy.md#live-development-interface)
for virtual input and detach. After detach, wait for the launcher to finish.
Outside saves, run `tools/deploy/stop_ps2link.sh` and check for both the SPU2
mute acknowledgement and loader reconnect. Use the production runner for timing
and walkthroughs. Host tests and file transfers cannot establish console gameplay.
