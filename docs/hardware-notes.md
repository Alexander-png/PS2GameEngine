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
