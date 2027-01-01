# Instructions for agents

Read README.md, docs/status.md and docs/quickstart.md first. This file is the working agreement.
The checked-in scripts and docs are sufficient for setup. Optional history in `.serena/memories/`
may help with investigation. Do not rely on another agent's memory or untracked sibling builds.

## Hard rules

1. **Never commit game content**: no `data.win`, textures, audio, `.gmpk`/`.GMP`, generated `gm_*.c`, extracted dumps, screenshots of games,
   or anything under `games/`, `converter/out/`, `scratch/`. `.gitignore` covers these; do not `git add -f`. Check `git status` before every commit.
2. **No copied code**: Butterscotch (AGPL) and UndertaleModTool (GPL) are reference reading only. Write our own implementation from the format
   knowledge; do not paste code, comments or tables from them. Same for any other emulator/engine source.
3. **No game-specific code in `engine/`**: per-game behaviour is converter config or runtime data. Games, DELTARUNE and Yellow included, must go through the same engine.
4. **No secrets**: the share password, IPs of personal machines and credentials never go into the repository.
5. Real hardware is the truth. A host or PCSX2 pass is not proof; ask the user to run the console test and read the uploaded logs.
6. Do not fabricate results: say what was and was not tested.

## Environment

- Use Bash on Linux. For a new checkout follow [the quick start](docs/quickstart.md).
  Run `sdk/fetch-tools.sh scratch/tools` once for the locked Linux x86-64 tools.
  In each shell set `export PS2DEV="$PWD/scratch/tools/ps2dev"` from the root when using that bundle.
  Existing full installations default to `/usr/local/ps2dev`. Run `sdk/setup.sh` and `sdk/build.sh`
  once, then `source sdk/env.sh` in every shell. Build the engine SDK serially.
- The engine uses the patched SDK without networking or gsKit. The two loader build scripts select
  the full network SDK. Keep tool revisions and checksums in `sdk/tools.lock` and the engine SDK pin
  in `sdk/setup.sh`. Update `sdk/UPSTREAM.md` when revising the SDK.
- If Serena is available, activate PS2GameEngine. Use paths and tools in the same workspace as the
  checkout. Capture long build logs under ignored `scratch/` and check exit codes before staging.

## Workflow

- For clean verification use a fresh checkout and an empty local stage. Pass its path explicitly
  to both `converter/build_game.sh` and `tools/deploy/deploy_gmrun.sh`. Defaults target the live share.
  Build with the user's own game files. Never copy generated objects from a previous checkout.
  Run the host smoke test in [quickstart.md](docs/quickstart.md) and
  `python3 -m unittest discover -s tools/deploy -p 'test_*.py'`.
- Both console runners build the HDD audio and logging modules automatically. Keep `BOOT.ELF`
  for normal play and use `DEVLINK=1` for `DEV.ELF`. Verify a full local stage with
  `python3 tools/deploy/verify_stage.py "$stage" tools/gmrun/DEV.ELF` after generating the full manifest.
- For hardware deployment mirror only intended files to the configured share, normally
  `/srv/ps2engine`. Preserve saves and logs. Run `python3 tools/deploy/mkmanifest.py /srv/ps2engine`
  with `--all` for the first sync or a music change. Verify the manifest after the final copy.
  Never stage the credential-bearing deployer ELF. Build it privately as described in the quick start.
- The user runs PS2Deployer to sync, launches the game, quits with physical SELECT+START to flush logs
  and runs PS2Deployer again to upload them. Inspect the newest `logs/gmrun-rNNN.txt` on the share.
- For remote work use [the PS2Link guide](docs/deploy.md). Start LINKPACK with matching HDD assets.
  Launch resets the console program. Avoid interrupting an active walkthrough or save. For live logs,
  controller commands and screenshots use `tools/deploy/run_ps2link.sh --dev tools/gmrun/DEV.ELF`
  and `python3 tools/deploy/devlink.py` in another shell. Detach and wait for the client before stopping.
  Confirm SPU2 mute and loader reconnect. The idle Browser chord is L1+R1+Start+Select for one second.
- After changing a struct in a header, delete `tools/gmrun/*.o` except the three `*_irx.o` (no header dependency tracking).
- Performance work: use the `draw-prof` lines first, then optimise; keep the semantic caches correct (`inst_epoch`, see hardware-notes.md).
- Keep debug code out of commits (temporary logging, inspectors). Use the profiler hooks and env-var debug of the host renderer instead.
- GS rules to remember: 14-bit UVs, RGBAQ state after flat draws, 1024 texel height limit, `float` only on the EE.
- Record durable findings: update `docs/hardware-notes.md`, `docs/status.md` and `sdk/UPSTREAM.md` when relevant; add detailed history to `.serena/memories/`.

## Code style

- C99, 4-space indent, short functions, comments explain why. The runtime must stay single-threaded and allocation-light in the frame loop.
- Python: standard library + Pillow only. Scripts take explicit paths; defaults are relative to the repository.
- Every user-facing change gets a line in docs when it changes a workflow.

## Commits

- Small logical commits with an imperative subject and a body that says why. Run no destructive git commands (reset --hard, force push) unless the owner asks.
- Agent-authored commits end with the trailer lines the harness provides (Co-Authored-By and session link).
- Do not push or create remotes unless asked. The project is AGPL-3.0 (LICENSE). Do not import code under an incompatible license.

## Where things are

See the table in README.md. Entry points: `engine/core/gml_inst.c` (instances, events, draw loop, profiler), `gml_lib.c` (builtin GML functions),
`gml_coll.c` (collision), `gml_draw.c` (draw functions), `room.c` (rooms, tile/background drawing), `platform/ps2/gfx.c` (GS), `converter/tools/gml2c.py` (code generator), `tools/gmrun/main.c` (console main loop).
