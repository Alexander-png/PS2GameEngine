# PS2 hardware lessons

The current test console is a PS2 FAT **SCPH-39008**. The previously tested **SCPH-39004** is awaiting repair.
Verify changes on the console because PCSX2 and real hardware can behave differently.
More detail is in `.serena/memories/`.

## PS2Link HDD launch and audio stop

For the [PS2Link workflow](deploy.md#remote-hdd-iteration-with-ps2link), use the packed loader.
On this console the raw low-memory loader gave a black screen. Sending just `ps2atad`
before the HDD runner produced `pack open failed`. Preloading `iomanX` then `ps2atad`
allowed the same executable to start with the assets on the HDD.

A PS2Link reset can leave the last audio buffer looping. After reset, run a separate
EE helper that loads FreeSD and calls `sceSdInit(0)` via an IOP module. Key off all
voices, clear master volume and MMIX on both cores, and read the registers back.
The helper returns `0x5001` on success. A second reset releases the helper and its
driver before another launch. The host checks a fresh `AUDIO.TXT` and the final
loader handshake. A successful transfer alone does not establish that the game
initialized or that the speakers went quiet.

The development runner uses a persistent `host:` connection. In r096 a remote SELECT press showed the FPS overlay
and CROSS advanced from `room_introstory` to `room_introimage`. A 640×480 readback paused play for roughly a second.
The SDK screenshot helper takes GS block units (framebuffer word address shifted right by six). Read the front buffer
after the swap and keep the width equal to the framebuffer stride. The 8-row buffer uses 20 KiB of EE memory.
Pad initialization timed out in this session. The input driver now continues checking an open port after a timeout.
Late pad connection was checked with a host stub and still needs a physical test.

On the SCPH-39008, LINKPACK CRC32 `DB95137C` returned to the Browser using the idle pad shortcut.
Keep the main thread asleep until the command thread releases the pad and wakes it. Returning zero
from `main` lets the runtime exit normally. The SDK's `ExecOSD` wrapper tried to write through an
uninitialized argument pointer because PS2Link disables TLB setup. The direct syscall after an IOP
reset left a black screen.

In r097 the physical pad initialized successfully. All 13 development commands were acknowledged,
including timed input, release, two framebuffer captures and detach. No live log lines were dropped.
The first stop reported no read of `AUDIO.ELF`. Retrying the stop confirmed both cores muted.
A subsequent production ELF transfer and stop also completed with a successful loader handshake.
Only the development session provided visual confirmation of game startup.

## Omega Flowey victory and Neutral ending (r116)

The tester defeated Omega Flowey and completed the Neutral ending on the
normal HDD build. The battle room ran for 7,048 frames in 232.875 seconds
at 30.3 FPS, with 378 instances at peak. The first scripted restart led
to `room_flowey_endchoice`, followed by `room_castle_exit` and
`room_undertale_end`. The ending ran for 7,915 frames in 261.076 seconds
at 30.3 FPS. The second scripted restart returned to the intro and menu.

All four writes to `undertale.ini` and both writes to `file9` returned
success. The runner logged 31 slow frames across the run and exited
cleanly. The asynchronous logger completed 56 writes with no errors or
overflows. The log ends on leaving the menu. Loading the post-ending
save after a fresh boot remains unverified.

## Omega Flowey R1 results (r111)

r110 used normal saves. r111 confirmed the phase 6 replay with RAM-only
saves. The help cutscene was active from 66.621 to 87.201 seconds. There
was a 160 ms frame at entry, followed by normal throughput. The opening
barrage also sustained 30 FPS. Times below use complete profiler windows.

| Segment | Log seconds | FPS | Peak instances | Step ms | Draw ms incl. wait | Frame-end wait ms |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Group healing | 68.2–83.3 | 30.3 | 32 | 0.61 | 21.09 | 6.49 |
| Opening barrage | 88.3–133.6 | 30.3 | 253 | 2.64 | 19.41 | 4.20 |
| Later barrage | 138.6–194.0 | 24.3 | 501 | 7.10 | 33.73 | 15.95 |

The intervening window averaged 27.0 FPS. In the later barrage the average
work before frame end reached 24.9 ms, above one 20 ms refresh. The wait
includes vblank. The roughly 41 ms cadence is consistent with missing a refresh.
Outside-room checks averaged 1.89 ms, collision events 0.87 ms and eye-shot
Step dispatch 1.33 ms. The two side stalks cost 7.65 ms per frame in Draw,
close to their 7.40 ms baseline during the opening barrage.

At peak, 412 of 501 instances were `obj_eyeshot_a`. The game can hide and
retain offscreen shots in memory mode for later restoration. The r112 investigation sampled
active, visible, saved and dormant counts at each window end.
The checkpoint-only r109 run ended too early to exclude a similar late drop.

## Rotating healing pickups

The green egg in the group heal rotates around its top-left origin at 2×
scale. Ignoring image_angle kept the pickup region to the right and below
the origin even at 180 degrees. The global rotation change in r114
broke ordinary attacks on hardware. That run stopped before healing.
In a fixed-seed R1 host replay with damage enabled, the fourth hit moved
from frame 597 to 490 and HP reached zero at frame 788 instead of 1001.

The runner opts only the group pickup object `obj_6heal`
into rotated Collision events. Room boundaries, queries and other
projectiles retain r113 behavior. The first 1,050 frames with damage
enabled matched r113's HP, invulnerability, instance and draw traces.
All six group pickups healed at 24 test angles each. The old egg position
missed at 180 degrees. A separate 7,400-frame run with damage suppressed
passed the healing phase.

Hardware r115 confirmed ordinary attacks recovered. The green pickups
looked aligned to the tester, with further checks deferred. R1 used RAM
saves. The run continued for 112 seconds after healing and averaged
30.3 FPS over 5,883 battle frames. The logger reported no errors or
overflows. Normal BOOT and DEV builds keep the pickup rule and eye-shot
optimization, skip the replay menu and use persistent HDD saves. Only
explicit FLOWEY_PROFILE=1 builds offer replay selection.

## Retained eye shots

The runner opts into sleeping hidden, inactive, unsaved
`obj_eyeshot_a` instances moving out of the room in memory mode. Both
snapshot and restore discard these shots. They stay addressable in creation
order. Their position and animation freeze, and they skip Step, Outside and
collision dispatch as a source. Script writes and explicit event handlers
wake them. Shots with a snapshot keep running so restoration still works.

In a fixed-seed, 7,400-frame float host replay with damage suppressed,
the texture draw trace, projectile counts and visible shot transforms
matched the baseline. Up to 276 shots slept. Median host Step time over
frames 4500–5499 dropped from 87.5 to 31 µs. The separate
`tools/gmltest/test_retained.c` exercises both snapshot paths and cleanup.
On hardware r112 confirmed R1 and 106 seconds after healing. Complete
windows averaged 30.3 FPS during healing, 30.2 in the first 45 seconds
of the barrage and 28.4 from 137.4 to 192.8 seconds of log time. In that
late interval Step averaged 2.77 ms, Outside 0.23 ms and collision dispatch
0.37 ms. Attack mixes differed from r111. At 187.7 seconds all 186 eye
shots were dormant. The last 25 seconds averaged 26.4 FPS with 23.1 ms
of work before frame-end wait. The two side stalks took 7.6 ms and the
three pipe objects 3.9 ms together per frame. Profile those Draw handlers
next. The `eyes now` samples can differ from the window peak.

## Side stalk and pipe rendering

In r112 the side stalks cost 7.59 ms per frame over the last 25 seconds.
Each animation frame uses 83,088 bytes including its palette, above the
64 KiB stream cache cutoff. The runner now reserves up to 5 MiB of extra
EE RAM for large assets listed by the current room. In room_floweyx this
is 5,220,224 bytes for 63 assets. Frames load on first use and the buffer
is released with the room. When the set exceeds the budget or allocation
fails, large assets continue streaming. GS uploads still occur.

The pipe scripts and rotated sprites reuse sine and cosine results keyed
by exact float bits. In a 7,400-frame R1 host replay with damage suppressed,
draw transforms and texture order matched the baseline. Replaying 19,773
simulated GS uploads through the pack loader reduced reads from 8,181 to
1,003, including 7,238 to 62 for the stalks. Palette and pixel bytes matched.
Hardware r113 confirmed the 63-frame cache and R1 replay. Healing ended
at 86.383 s. The next 21 full windows averaged 30.2 FPS. The last 11
windows (137.382–192.681 s) averaged 30.15 FPS versus 28.42 in r112.
Side stalks fell from 7.60 to 1.23 ms per frame. Pipes averaged 2.25 ms
in the seven late windows with all three handlers in the top six, down
from 3.91 ms across r112's late windows. Attack mixes differed and peak
instances fell from 406 to 306.

Only the 182.621–187.661 s window dipped below 30 FPS (28.6). It included
3,898 GS uploads, 3,662 RAM hits and 3.37 ms per frame in obj_f_handgun
Draw. The next window recovered to 30.3 FPS. Across the run 27 frames
exceeded 1.5 steps versus 142 in r112. Logging drained without errors.

## Omega Flowey replay profiling (r109)

Resuming at the final checkpoint gave 30.3 FPS over 1,549 battle frames with
148 instances at peak. This run skipped the group healing sequence. Compare
against r108, which entered the finale during uninterrupted play. Investigate
instance lifetimes across phases before attributing the difference to rendering.

For the profiling builds only, press one button during the five-second startup
screen. **R1** starts the battle segment leading to the yellow SOUL. Call for
help, watch the group heal and continue for at least 90 seconds into the barrage.
**L1** starts the full battle from the first attack sequence, bypassing the
post-Asgore story. Both use a temporary checkpoint. Game writes remain in RAM
across scripted restarts and disappear when the runner exits. Logs still go to
the HDD. Waiting five seconds loads the actual checkpoint with normal saving.
Quit with SELECT+START and sync logs with PS2Deployer.

Build from the project root after sourcing the SDK, with GEN pointing to the
generated Undertale 1.0u3 sources. These targets have distinct main and runtime
objects. Strip the named outputs before staging as BOOT.ELF and DEV.ELF.

```bash
make -C tools/gmrun GEN="$GEN" EXTRA=-DHDD_BOOT FLOWEY_PROFILE=1
make -C tools/gmrun GEN="$GEN" EXTRA=-DHDD_BOOT FLOWEY_PROFILE=1 DEVLINK=1
mips64r5900el-ps2-elf-strip -o "$stage/BOOT.ELF" tools/gmrun/flowey.elf
mips64r5900el-ps2-elf-strip -o "$stage/DEV.ELF" tools/gmrun/flowey-dev.elf
```

The temporary soul and eye-shot counters used for r111–r115 have been removed.
Five-second windows report the busiest Step and Draw objects, population at
peak, collision and outside checks, depth sorting, GS wait and texture traffic.
Step counts include Begin, normal and End Step dispatch. Scope timings overlap
the event totals. The last partial interval is dumped on exit. Host tests verified
both replay entries, timeout, and RAM save isolation across a scripted restart.
See r111 above for PS2 profiling results.

## Omega Flowey finale (r108)

The tester reached the final phase and confirmed the TV colors match the original.
The battle averaged 29.6 FPS over 11,340 frames. The log records a normal exit
with 77 completed log writes, zero errors and zero overflows.

The two largest upload bursts match the finger attack pattern from the host trace.
The log has no attack labels. At 26.22–36.22 s the two windows averaged 30.3 FPS
with 2,574 RAM hits out of 3,001 uploads. At 121.50–131.54 s they averaged
29.5 FPS with 2,267 hits out of 2,664. The busiest five seconds of each burst
had a combined 91.3% hit rate. Individual stalls still occurred, including a
100 ms frame at 34.82 s. Across all 76 logged windows the cache served 11,961
of 23,957 uploads. These counts measure avoided pack reads, not bytes.

The six windows from 357.075 to 387.175 s averaged 24.6 FPS with only 1,275
uploads and 509 RAM hits. Profile Step, Draw, GS wait and instance counts in
this phase before changing cache size. The room peak of 717 instances has no
timestamp in this log. See r111–r113 above for the follow-up measurements.

## Omega Flowey finger attack (r107)

The room averaged 28.7 FPS over 3,332 frames after the eviction change, up
from 20.9 FPS in the shorter r106 run. The two runs covered different phases.
The tester reported a drop during the finger attack after the first SOUL.
The slow-frame log limit had already been reached by then.

An isolated host replay with damage suppressed showed eight different hand
animation frames drawn together. Replaying the simulated GS uploads for frames
3073–3330 through the pack loader reduced reads from 4,488 to 368. All palette
and pixel bytes matched direct reads. The runner now reserves a fixed 2 MiB
EE cache for assets up to 64 KiB, falling back to direct reads on allocation
failure. GS uploads still occur. Five-second windows with at least 100 uploads
log FPS and RAM hits. See r108 above for hardware results.

The TV uses the current rescue index. In the host replay it showed cyan during
the knives and help prompt, then orange during healing as soon as the checkpoint
advanced, before the glove phase. No color remapping was applied.

## Omega Flowey (r106)

A fresh launch from the r105 save reached Flowey’s intro and battle. The player
reported no graphical artifacts. In `room_floweyx`, 1,169 frames ran at 20.9 FPS.
Step averaged 0.75 ms and Draw averaged 44.81 ms including 10.97 ms waiting for
the GS and vblank. The runner uploaded 198,292 KiB across 16,768 uploads and
evicted 16,796 textures. Each upload requires a synchronous pack read.

The room holds handles for 110 assets, including a long animation. Evicting
unreferenced textures first kept stale animation frames resident while repeatedly
discarding dynamic sprites. The GS cache now prioritizes the last frame drawn,
using handle ownership only to break ties. Captures remain pinned.

Replaying 1,169 frames of a host draw trace with the PS2 page allocator and
room references reduced simulated uploads from 15,583 to 1,310 and pixel traffic
from 196,565 to 78,444 KiB. This isolates eviction policy and does not measure
console FPS. See r107 above for the hardware comparison.

## Asgore intro (r104)

The player reported missing sprites during the swing and a softlock after the
SPARE button shattered. The battle room still ran at 30.4 FPS and exited normally.
The renderer now honors scripted `background_color` changes on the next frame and
clears the override on room exit. This makes the black silhouettes visible on white.

A host replay with single precision and rounding toward zero reproduced the stall.
Adding 0.05 per tick missed the music cue at 5.5 and the battle transition at 7
with the old 1e-5 tolerance. The float runtime now uses 3e-5. The double runtime
keeps 1e-5. The same replay showed the silhouettes, shattered the button at frame
868 and created the combat boss at frame 1029. The player beat Asgore in r105.

## Post-Asgore restart (r105)

After Asgore was spared, r105 wrote `file8` and `undertale.ini` successfully.
The white room called `game_end` and kept drawing at 30.3 FPS because the builtin
only logged the request. Both `game_end` and `game_restart` now start a new
game session from room zero at the next step. This applies to every converted
game. SELECT+START still exits the runner. Storage, the RAM save mirror, logging
and PS2 services remain active across a scripted restart.

Run `tools/gmltest/test_restart.sh <gmltest> <GAME.GMP>` with the Undertale
graphics harness. It uses a temporary save directory. The host reached
`room_f_intro` after the cutscene restart and after a fresh launch with the
generated checkpoint. A console launch from r105 tests checkpoint loading.
Verifying the in-process restart on hardware requires another scripted exit.

## Muffet chase (r099)

The battle ran for 4,415 frames at 30.3 FPS. The player reported invisible hazards
that still dealt damage. The attack captures the battle area during Draw, covers it
and redraws the snapshot with a moving origin. A host scene using the generated
events reproduced the blank area. The old 64×64 crop missed both hazards.
A 392×248 test capture with the requested pivot restored both on the host.

On PS2, finish queued drawing before a local GS copy from the active draw target.
Between frames use the displayed buffer. Allocate PSMCT32 capture pages in 64×32
units, pin them until release and use the same stride for transfer and sampling.
The 392×248 example occupies 56 pages (448 KiB) while live.

The player confirmed that the invisible hazards were fixed on PS2. In r100 the
Muffet battle ran for 8,122 frames at 30.3 FPS, then play continued through the CORE.
Runs r100–r103 all exited normally. In r103 the final writes to `file0`, `file9` and
`undertale.ini` succeeded in `room_castle_finalshoehorn` before the throne room.
The save coincided with an 819 ms frame, consistent with the known save pause.

The same screen capture script is used by wave effects, the lab camera and
elevator, and the Flowey heart defeat effect. The latter requests a full
640×480 snapshot. Check these separately on hardware when encountered.

## Graphics (GS)

- **UV registers are 14 bits (12.4 fixed point).** A source coordinate of texel 1024 (16384) wraps to 0. A sprite whose
  source rectangle ends at texel row/column 1024 is drawn with garbage. `uvfix()` in `engine/platform/ps2/gfx.c`
  clamps UV to 0x3FFF in `ge_gfx_draw_xf`. The host renderer has no such limit, so only the console showed it.
- **RGBAQ state.** Flat (untextured) polygons write raw RGB, textured draws write the 0x80-scaled form. After a flat
  draw the cached colour is stale; `col_ok` forces a rewrite. Without it textured draws came out about 2x too bright.
- Texture height is limited to 1024 texels: large backgrounds are split into 1024-row bands by the packer, tiles are split at band borders.
- VRAM layout: two 150-page framebuffers, a 16-page CLUT region (first CLUT block at page 300), textures from page 316. Textures are
  allocated whole pages; T8 CLUTs are 4 blocks aligned, T4 CLUTs one block. `tbw = (stride + 127) & ~127`.
- Texture upload goes one GS page row at a time (64 rows for T8, 128 for T4); bigger single transfers misbehaved.
- Textures are PSMT4/PSMT8 with a palette; T8 CLUT entries are in CSM1 order (index bits 3 and 4 swapped), alpha 0..0x80.

## CPU

- The EE FPU is single precision only: `gm_real_t` is `float` on the console (`-DGM_REAL_FLOAT`). Avoid `double` in hot paths; it is emulated in software.
- Pointer chasing over all instances is cache-cold. The runtime keeps a first-instance cache and per-target collision candidate lists
  keyed by `inst_epoch`, which any code that creates, destroys or changes the object of an instance must bump (`gml_inst.c`).
- `collision_circle` and `draw_circle` were the hot spots in the slowest room (16 to 29 fps after caching and lookup tables).
- Strings in GML are UTF-8 code points, not bytes (the Russian build depends on it).

## Audio

- SFX in a bank in SPU RAM, music streamed from the HDD by an IOP thread (`engsnd`), two stream slots, ring of two 32 KB halves per channel.
  Loop flags are patched in the ADPCM blocks at run time. Details: `.serena/memories/game_unpacking.md` (audio sections).

## Storage and network

- Boot from HDD (`-DHDD_BOOT`); the deployer syncs files. Logs go to the HDD and are uploaded by the deployer ([deploy.md](deploy.md)).
- SMB1/NTLMv1 only ([smb-share.md](smb-share.md)).
- The pinned ps2sdk includes the upstream libmpeg D3/D4 QWC fix for pictures over 1023 macroblocks. See [the regression test](../tools/mpegtest/README.md) for the comparison with the earlier decoder.

### Hotland timing probe r088

The HDD run recorded 732 non-transition frames in `room_fire5` and 546 in `room_fire6`. The probe logged frames at or above 50 ms. Window averages include spikes and exclude room changes. Weight each window by its frame count.

| Room | Collision dispatch | Lava draw | VSync wait | Slow gameplay frames |
| --- | ---: | ---: | ---: | --- |
| `room_fire5` | 23.59 ms | 0 | 7.41 ms | 4 × 60 ms |
| `room_fire6` | 0.81 ms | 16.61 ms | 15.58 ms | 4 × 60 ms and 1 × 80 ms |

- Frames 271, 298, 608, 2182, 2199, 2223 and 2432 each spent 10.86–24.09 ms in one synchronous texture read of 208–1,008 bytes. All seven assets (3,520 bytes total) appear in the converter's code or heuristic room sets for the corresponding room. They include walking frames, steam effects and a heart. Test a bounded subset first. Loading the entire code and heuristic lists would read over 500 KiB per room before accounting for residency.
- Frame 312 spent 3.23 ms reading the sound bank for sound 95 and 14.95 ms in sound RPCs. Frame 591 spent 24.48 ms reading the bank for sound 29 and 11.11 ms in sound RPCs. RPC time covers all sound calls on each frame. Only sound 29 appears in the room's predicted sound list of these two.
- The display wait is included in draw time. Frame durations line up with 20 ms refresh intervals. A small read can push presentation to the next interval. The probe measures elapsed read time and cannot distinguish disk latency from IOP contention.

### Collision candidate cache r089

Both visits to `room_fire5` reached the 30 FPS target (30.5 and 30.4 FPS). Compared with r088, weighted collision dispatch fell from 23.59 to 1.52 ms across 732 and 1,134 non-transition frames respectively. Room summaries including transitions showed step time falling from 26.66 to 4.61 ms. The two 60 ms gameplay frames involved a texture read (450) and sound loading (673).

The shorter `room_fire6` visit averaged 25.9 FPS over 8.84 seconds. Lava drawing averaged 14.90 ms over 228 non-transition frames. Two texture reads and two sound loads dominated the four 60 ms frames. Collision time includes handler work, so the sound bank read and RPCs on frame 243 overlap the collision timer.

### Lava rendering r090

Build `9D3F1B86` reached 30.3 FPS across four visits to `room_fire6` (2,479 frames in 81.818 s). The weighted lava draw fell from 14.90 ms in r089 to 7.55 ms across 2,475 non-transition frames. `room_fire5` averaged 30.2 FPS. The final room `room_fire6A` averaged 30.4 FPS over 575 frames with no in-room spikes at or above 50 ms. Its three complete 150-frame windows averaged 7.79 ms lava and 0.37 ms collision dispatch.

Only two in-room spikes occurred across these three rooms, both in `room_fire6`. Frame 355 took 60 ms including 20.75 ms for sound 29 and 11.12 ms in sound RPCs. Frame 7316 took 100 ms including 76.28 ms to read asset 124. The deployed pack references just one 20×20 source rectangle at (20, 40) nine times near x=760–780 in this room, yet residency requires the entire 197,632-byte tileset. Other rooms share the asset. A small sprite prefetch alone would miss this case.

### Hidden tiles in room_fire6

The 193 KiB read in r090 was the first 1,024-row band of `bg_tundratiles` (asset 124 in this pack). The converter splits tall backgrounds by height, retaining a reference to a whole band for each source rectangle. The PS2 renderer rejects offscreen draws before residency but cannot see later overdraw. One visible placement triggers a synchronous palette and pixel read into the shared staging buffer. Other placements reuse the resident texture until eviction. The 186×1,024 T8 band has a 192-byte file stride and 256-pixel GS buffer width, occupying 32 contiguous 8 KiB pages plus palette. The room's 91 evictions are a visit total, not a per-upload measurement.

Items 37–45 all sample the same opaque 20×20 square at (20, 40). Items 422–428 from `bg_firetiles` fully cover them at the same depth in stable draw order. A scratch scan of the deployed pack considered only untransformed, untinted static tiles covered by a single later tile at the same depth with fully opaque decoded pixels. It flagged 33 placements in this room, including all nine using asset 124 and all five using asset 512 (`bg_icecave`). Omitting the nine alone or all 33 yielded identical static-layer RGB output in 231 host views (320×240, camera x=440–540 by 5, y=0–200 by 20). Removing asset 509 instead changed every view. The whole-pack scan flagged 4,052 placements in 122 rooms and 20 room/asset pairs with no remaining static use. Only the sampled views in this room were compared. No converted pack or PS2 behavior was changed.

The subsequent converter build (pack CRC `024E0D11`, same runner as r090) removes 4,052 tile records and 20 room texture references. GMS1 only, with unchanged pack format. Static layers matched at native room resolution in all 122 changed rooms. Host checks also matched 231 camera views at 2× scale in `room_fire6` and 780 gameplay frames across `room_fire5` and `room_fire6`. The two tilesets remain available to other rooms. Hardware run r091 reached the cooking show entrance without reported culling artifacts. The three visits to `room_fire6` averaged 30.14 FPS across 1,290 frames, with zero texture evictions and no repeat of the 193 KiB stall.

Five Hotland gameplay frames exceeded 50 ms outside transitions. Frame 197 spent 58.82 ms in the sound bank read for `snd_textnoise` inside collision dispatch. Frames 986 and 2837 spent 47.44 and 41.94 ms reading `spr_maincharau` frame 3 (528 bytes) and `spr_alphysface_5` (1,440 bytes). Frames 5810 and 7155 in the shooting puzzle rooms coincided with successful synchronous `file9` writes. Their 140 and 180 ms frame times include other work and the probe did not time saves separately.
