# Status

## Works (verified on real hardware unless noted)

- Undertale v1.0u3 (Russian): playable through the Ruins, Snowdin, Waterfall, Hotland and the CORE, including the Asgore fight and spare sequence (r105), Omega Flowey victory and the [Neutral ending](hardware-notes.md#omega-flowey-victory-and-neutral-ending-r116) (r116); sound and music; saves; room backgrounds (script driven
  `background_*`; Snowdin Town background verified on the host only).
- Converter: textures, sprites, tilesets, rooms (GMS1 and GMS2 parsers), audio, bytecode to C for GMS1 bytecode; reproducible pack.
- Host harness with a software renderer for headless room checks and screenshots.
- Profiling hooks, log upload loop, SMB deployment. gmrun streams diagnostics through the embedded englog IOP service. Console run r086 recorded 17 completed background writes with zero errors or overflows. The tester confirmed the periodic pauses are gone.
- [PS2Link HDD launch and stop](deploy.md#remote-hdd-iteration-with-ps2link) with driver preloading, SPU2 mute readback and loader reconnection.
- [Live PS2Link development](deploy.md#live-development-interface) via a separate `DEV.ELF`. On the SCPH-39008, runs r096 and r097 streamed logs, accepted controller commands, captured the overlay and title, and detached successfully. The idle loader shortcut returned to the Browser.

## Hardware milestones

- [x] Defeat Omega Flowey on PS2. The tester confirmed victory in [r116](hardware-notes.md#omega-flowey-victory-and-neutral-ending-r116). The battle averaged 30.3 FPS with no reported softlock, crash or runtime error.
- [x] Complete the Neutral ending. The game returned to the main menu after the ending in r116.
- [ ] Load the post-Neutral save after a fresh boot and continue to the True Pacifist ending.

## Reproducing the hardware workflow

The [quick start](quickstart.md) covers toolchain pins, the automatic HDD audio driver build,
PS2Deployer with log uploads, LINKPACK and first-sync validation. Only the local deployer
binary contains credentials. Keep it outside the share.

Clean-checkout verification on Linux x86-64 used the pinned bundle, public source checkouts
and a local Undertale v1.0u3 Russian installation. All 335 rooms converted, the host entered
the intro and the game pack matched hardware CRC32 `024E0D11`. Both runners, the audio helper,
LINKPACK and PS2Deployer built successfully. All 11 offline tests and all 158 first-sync
manifest checks passed, including 153 music files. Rebuilding the runners preserved their hashes.
These fresh executables differ from the previously deployed builds. The new bundle and test
network configuration have only been checked on the host. A hardware test still needs the
console's real settings, an SMB sync, a load, a quit and a log upload.

## PS2Link follow-ups

Continue the hardware walkthrough with the production runner. These improvements can wait.

- [ ] Report exceptions over the network and resolve EPC and RA against the matching ELF and linker map.
- [ ] Investigate intermittent missing transfer requests and retry only when safe to avoid running a command twice.
- [ ] Test connecting a physical pad after startup times out.
- [ ] Report loader version and capabilities during the handshake.
- [ ] Explore framebuffer capture outside development builds and remote exit to the Browser.

## Hotland investigation

- [x] Isolate gameplay spikes from transitions. Hardware run r088 caught nine 60–80 ms frames in these two rooms. Seven had blocking texture reads and two had sound bank reads plus audio RPCs. See [hardware notes](hardware-notes.md#hotland-timing-probe-r088).
- [ ] Test bounded prefetch of small sprite frames using converter room sets. Compare gameplay spikes and transition times on hardware. Profile sound effect preloading separately.
- [x] Cache collision event candidates. On hardware in `room_fire5`, collision dispatch fell from 23.59 to 1.52 ms per frame and throughput rose from 24.8 to 30.4 FPS (r088 to r089). The tester reported smoother gameplay. Host event tests and framebuffer comparisons passed.
- [x] Optimize lava drawing. Hardware run r090 with build `9D3F1B86` averaged 30.3 FPS in `room_fire6`, with lava drawing down from 14.90 to 7.55 ms. The combined conveyor and lava room `room_fire6A` averaged 30.4 FPS.
- [x] Trace the 193 KiB read on r090 frame 7316. All nine placements in `room_fire6` are hidden by later opaque tiles. See [hardware notes](hardware-notes.md#hidden-tiles-in-room_fire6).
- [x] Cull fully covered static GMS1 tiles before collecting texture references. Pack `024E0D11` removes 4,052 items across 122 rooms. All changed static maps matched on the host.
- [x] Hardware run r091 traversed `room_fire6` and `room_fire6A` and continued to `room_fire_cookingshow`. No visible culling artifacts reported. The previous 193 KiB stall did not recur and the three visits to `room_fire6` recorded zero texture evictions.

## Deferred pauses (hardware runs r086 and r091)

- [ ] Investigate the 320 ms menu frame that coincided with the file9 save. The same write coincided with 140 and 180 ms frames in the two shooting puzzle rooms in r091. Time the save separately before attributing the pause.
- [ ] Profile battle entry (180–200 ms) separately from normal battle updates.
- [ ] Profile entry to the laboratory (160 ms) separately from gameplay inside it.

## Backlog

- [ ] Investigate [rotating healing pickups](hardware-notes.md#rotating-healing-pickups) after the walkthrough. Check all six shapes at different angles, especially the green egg. Compare contact at the visible edges and just outside on both sides. The r115 hardware impression was positive but inconclusive.

- Undyne pre-battle cutscene (room_water_undynefinal): zoom (view_wview/hview) and tilt (`view_angle`, whole-screen rotation in `ge_gfx_draw_xf`/`ge_gfx_flat`) run on hardware and the view is centred on the trigger object; still to compare with the original frame by frame (flash/fade colours, tilt angles, huge rotated fader quads are not clipped in the rotated path).
- Screen-capture sprites (`sprite_create_from_surface`) now retain the requested dimensions and origin. Four slots share texture VRAM. [Muffet chase](hardware-notes.md#muffet-chase-r099) verified on the host and confirmed fixed on PS2 in r100.
- Undertale Yellow and DELTARUNE: the newer ("V2") bytecode in `gml2c.py`; GMS2 layers, sequences, shaders; DELTARUNE video playback is verified only in test programs.
- Large arrays in the credits rooms; precise collision masks for GMS2 formats; blend/stretch for dynamic backgrounds.
- Speed: `obj_snowfloor` script; generally any room under 30 fps (build with `-DGM_PROFILE` to check the `draw-prof` lines).
- Tooling: header dependency tracking in `tools/gmrun/Makefile`; log run-number collisions; HDD free-space query.
- Retest by the user: Snowdin Town background and the cleaned release build on the console.
