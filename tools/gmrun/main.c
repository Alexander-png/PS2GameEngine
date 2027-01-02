// gmrun: runs a converted GameMaker game (generated code from converter/gml2c.py + a GMPK v4 pack) on the PS2.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <debug.h>
#include <graph.h>
#include "ge/gfx.h"
#include "ge/io.h"
#include "ge/log.h"
#include "englog.h"
#ifdef GM_DEVLINK
#include "devlink.h"
#endif
#include "ge/input.h"
#include "ge/room.h"
#include "gml/gml_rt.h"

#ifndef EXIT_SECS
#define EXIT_SECS 0                     /* 0 = run until SELECT+START */
#endif
#ifndef START_ROOM
#define START_ROOM 0
#endif
void gml_draw_init(ge_pack_t *p);
int gmrun_audio_init(void);

/* ---- input: pad -> GameMaker virtual keys ---- */
static unsigned pad_now, pad_prev;
static unsigned vk_mask(int vk)
{
    switch (vk) {
    case 37: return GE_BTN_LEFT;
    case 38: return GE_BTN_UP;
    case 39: return GE_BTN_RIGHT;
    case 40: return GE_BTN_DOWN;
    case 90: return GE_BTN_CROSS;       /* Z: confirm */
    case 88: return GE_BTN_CIRCLE;      /* X: cancel */
    case 67: return GE_BTN_TRIANGLE;    /* C: menu */
    case 13: return GE_BTN_START;       /* Enter */
    case 16: return GE_BTN_L1;          /* Shift */
    case 17: return GE_BTN_R1;          /* Ctrl */
    default: return 0;
    }
}
static unsigned key_state(int vk)
{
    unsigned m = vk_mask(vk);
    if (!m) return 0;
    unsigned down = (pad_now & m) != 0, was = (pad_prev & m) != 0;
    return down | ((down && !was) << 1) | ((!down && was) << 2);
}

/* ---- save files: HDD when available, always mirrored in RAM so a disc/emulator run still behaves ---- */
typedef struct { char *name; void *data; int len; } ramfile;
static ramfile rf[64];
static int nrf;
#ifdef FLOWEY_PROFILE
static int replay_only;
#endif
static ramfile *rf_find(const char *name) { for (int i = 0; i < nrf; i++) if (!strcmp(rf[i].name, name)) return &rf[i]; return NULL; }
static void *fs_read(const char *name, int *len)
{
    ramfile *r = rf_find(name);
    if (r) {
        if (r->len <= 0) return NULL;
        void *b = malloc(r->len + 1);
        memcpy(b, r->data, r->len);
        *len = r->len;
        return b;
    }
    char path[128];
    snprintf(path, sizeof path, "save/%s", name);
    int sz = 0;
    void *d = ge_io_read_all(path, &sz);
    if (!d) return NULL;
    void *b = malloc(sz + 1);
    memcpy(b, d, sz);
    ge_io_free(d);
    *len = sz;
    return b;
}
static int fs_write(const char *name, const void *data, int len)
{
    ramfile *r = rf_find(name);
    if (!r) {
        if (nrf == 64) return -1;
        r = &rf[nrf++];
        r->name = strdup(name); r->data = NULL; r->len = 0;
    }
    free(r->data);
    r->len = len < 0 ? 0 : len;
    r->data = r->len ? malloc(r->len) : NULL;
    if (r->len) memcpy(r->data, data, r->len);
#ifdef FLOWEY_PROFILE
    if (replay_only) return 0;
#endif
    char path[128];
    snprintf(path, sizeof path, "save/%s", name);
    /* PFS/fileXio on real hardware lost the unaligned tail of a file when reading it back (a save lost its last
     * 9 bytes: the room number): pad the on-disk copy with blank lines up to a multiple of 512 (parsers skip them) */
    int plen = r->len ? (r->len + 511) & ~511 : 0;
    char *pad = plen ? malloc(plen) : NULL;
    if (plen && !pad) { ge_log("save padding allocation failed: %s", name); return -1; }
    if (pad) { memcpy(pad, data, r->len); memset(pad + r->len, '\n', plen - r->len); }
    int wr = ge_io_write(path, pad ? pad : "", plen);          /* fails on disc: RAM copy only */
    free(pad);
    ge_log("fs_write %s len=%d -> %d", name, len, wr);
    return 0;
}
static void hk_log(const char *m) { ge_log("%s", m); }


/* ---- profiling helpers ---- */
#define CYC_US 295u
static inline unsigned cyc(void) { unsigned c; __asm__ volatile("mfc0 %0, $9" : "=r"(c)); return c; }
#ifdef GM_PROFILE
#include <malloc.h>
extern unsigned (*gm_prof_cyc)(void);
extern void gm_prof_dump(void (*out)(const char *, unsigned long long, unsigned));
extern void gm_prof_step_dump(void (*out)(const char *, unsigned long long, unsigned),
                              void (*count)(const char *, unsigned));
static void prof_out(const char *name, unsigned long long c, unsigned n)
{
    ge_log("  %s %s %llu us/%u calls", !strncmp(name, "fn:", 3) ? "scope" : "draw-prof", name, c / CYC_US, n);
}
static void step_out(const char *name, unsigned long long c, unsigned n)
{
    ge_log("  step-prof %s %llu us/%u calls", name, c / CYC_US, n);
}
static void count_out(const char *name, unsigned n) { ge_log("  peak %s %u", name, n); }
static int heap_used(void) { struct mallinfo mi = mallinfo(); return mi.uordblks; }
#endif
typedef struct { unsigned step, draw, gs; int inst; } frame_t;
typedef struct { unsigned n, step_sum, step_max, draw_sum, draw_max, gs_sum, gs_max, inst_max; } prof_t;
static void prof_add(prof_t *p, const frame_t *f)
{
    p->n++; p->step_sum += f->step; p->draw_sum += f->draw; p->gs_sum += f->gs;
    if (f->step > p->step_max) p->step_max = f->step;
    if (f->draw > p->draw_max) p->draw_max = f->draw;
    if (f->gs > p->gs_max) p->gs_max = f->gs;
    if ((unsigned)f->inst > p->inst_max) p->inst_max = f->inst;
}
static unsigned gs_cyc;
static void (*orig_draw_end)(void);
void gml_draw_debug(int x, int y, const char *str);
static int overlay =
#ifdef OVERLAY_ON
    1;
#else
    0;
#endif
static char ov_line[2][96];
static void timed_draw_end(void)
{
    if (overlay) { gml_draw_debug(2, 2, ov_line[0]); gml_draw_debug(2, 12, ov_line[1]); }
    unsigned c = cyc(); if (orig_draw_end) orig_draw_end(); gs_cyc += cyc() - c;   /* frame_end waits for the GS to finish */
}
static void log_room_summary(const char *what, int r, const prof_t *p, unsigned ms, const unsigned *u0)
{
    if (!p->n) return;
    unsigned st[4]; ge_gfx_stats(&st[0], &st[1], &st[2], &st[3]);
    ge_log("room %s %s: %u frames in %u ms (%.1f fps) | step avg %u max %u us | draw avg %u max %u us | gs avg %u max %u us | max inst %u | tex +%u uploads +%u evict +%u KB",
           what, r >= 0 ? gm_rooms[r].name : "?", p->n, ms, p->n * 1000.0f / (ms ? ms : 1), p->step_sum / p->n, p->step_max, p->draw_sum / p->n, p->draw_max,
           p->gs_sum / p->n, p->gs_max, p->inst_max, st[0] - u0[0], st[1] - u0[1], (st[2] - u0[2]) / 1024);
}

/* An inactive shot with no snapshot is destroyed by either save or
 * restore. Saved shots must continue to run, even while invisible. */
static int eye_obj = -1;
static gm_sleep_condition eye_rule[3];

static void flowey_setup(void)
{
    if (gm_find_object("obj_vsflowey_heart") < 0) return;
    gm_set_rotated_collision_source(gm_find_object("obj_6heal"));
    eye_obj = gm_find_object("obj_eyeshot_a");
    eye_rule[0] = (gm_sleep_condition){gm_vid("active"), 0};
    eye_rule[1] = (gm_sleep_condition){gm_vid("memorymode"), 1};
    eye_rule[2] = (gm_sleep_condition){gm_vid("saved"), 0};
    gm_sleep_outside(eye_obj, eye_rule, 3);
}

#ifdef FLOWEY_PROFILE
#include "flowey_profile.h"
#endif

int main(int argc, char **argv)
{
#ifdef HDD_BOOT
    /* Disc boots lack the HDD drivers supplied by the console launcher. */
    int disc = argc > 0 && argv[0] && !strncmp(argv[0], "cdrom0:", 7);
    int io_r = disc ? ge_io_init(NULL, NULL) : ge_io_init("hdd0:+DEVGAME", "/current");
#else
    int io_r = ge_io_init(NULL, NULL);
#endif
#ifdef GM_DEVLINK
    if (io_r == 0 && !strcmp(ge_io_source(), "hdd")) devlink_start();
#endif
    ge_log_init("gmrun", ENGLOG_CAPACITY);
    ge_log("storage init result %d, source %s", io_r, ge_io_source());
    int pad_r = ge_input_init();
    ge_log("pad init result %d", pad_r);
    ge_gfx_init(640, 480);
    ge_pack_t *p = ge_pack_open("GAME.GMP");
    if (!p) { ge_log("pack open failed"); ge_log_save(); init_scr(); scr_printf("pack open failed\n"); for (;;) sleep(1); }
    ge_log("pack: %d rooms, %d sprites, %d fonts", ge_pack_room_count(p), ge_pack_sprite_count(p), ge_pack_font_count(p));
    gm_hk.key_state = key_state;
    gm_hk.fs_read = fs_read;
    gm_hk.fs_write = fs_write;
    gm_hk.log = hk_log;
    gml_draw_init(p);
    gmrun_audio_init();
    gm_init();
    flowey_setup();
    ge_pack_set_room_cache_limit(p, 5u * 1024 * 1024);
    if (ge_pack_enable_cache(p, 2u * 1024 * 1024) != 0)
        ge_log("texture cache unavailable, streaming directly");
#ifdef BOOT_SCRIPT      /* dev shortcut: run a game script (e.g. SCR_GAMESTART) so globals exist when starting in a gameplay room */
    for (int q = 0; q < gm_nscripts; q++) if (gm_scripts[q].fn && !strcmp(gm_scripts[q].name, BOOT_SCRIPT)) {
        int ot = gm_find_object("obj_time"); gm_inst *t = gm_obj1(ot); if (!t) t = gm_instance_create(0, 0, ot);
        gm_scripts[q].fn(t, t, 0, NULL);
    }
#endif
#ifdef FLOWEY_PROFILE
    flowey_select(p);
#endif
    gm_goto_room(START_ROOM);
    ge_log("start: room %d, %d objects", START_ROOM, gm_nobjs);
    englog_start();
    unsigned next = ge_time_ms(), t_end = EXIT_SECS ? ge_time_ms() + EXIT_SECS * 1000u : 0;

    /* ---- profiling: EE cycle counter (COP0 Count, 294.912 MHz) around step / draw / GS wait; room summaries and a 5 s overlay window ---- */
    prof_t room = {0};
    unsigned t_log = ge_time_ms(), frames = 0, late = 0, slow = 0;
    int cur_room = gm_room_cur;
    int ema_step = 0, ema_draw = 0, ema_gs = 0; float fps_now = 0;
    unsigned room_t0 = t_log;
    unsigned cache_hits = 0, prev_up = 0;
    unsigned rm_u[4]; ge_gfx_stats(&rm_u[0], &rm_u[1], &rm_u[2], &rm_u[3]);
#ifdef GM_PROFILE
    prof_t win = {0};
    unsigned us_u[4]; memcpy(us_u, rm_u, sizeof us_u);
    gm_prof_cyc = cyc;
#endif
    orig_draw_end = gm_hk.draw_end;
    gm_hk.draw_end = timed_draw_end;
    for (;;) {
        unsigned now = ge_time_ms();
        if (t_end && now >= t_end) break;
        if (now < next) { graph_wait_vsync(); continue; }
        unsigned step_ms = 1000u / (unsigned)(gm_room_speed > 0 ? gm_room_speed : 30);
        if (now > next + step_ms) late++;                       /* the previous frame took longer than one game step */
        next += step_ms;
        if (now > next + 250) next = now;
        pad_prev = pad_now;
        pad_now = ge_input_poll();
        if ((pad_now & (GE_BTN_SELECT | GE_BTN_START)) == (GE_BTN_SELECT | GE_BTN_START)) break;
#ifdef GM_DEVLINK
        /* Only the physical controller can quit. Do not fast-forward after a capture. */
        pad_now = devlink_poll((unsigned)gm_frame, gm_room_cur < 0 ? "-" : gm_rooms[gm_room_cur].name, pad_now);
        unsigned after_poll = ge_time_ms();
        if (after_poll - now > step_ms) next = after_poll + step_ms;
#endif
        unsigned c0 = cyc();
        gm_step();
        unsigned c1 = cyc();
        gs_cyc = 0;
        gm_draw();
        unsigned c2 = cyc();
        frame_t f = { (c1 - c0) / CYC_US, (c2 - c1) / CYC_US, gs_cyc / CYC_US, gm_instance_count(-1) };
        frames++;
        prof_add(&room, &f);
#ifdef GM_PROFILE
        prof_add(&win, &f);
#endif
        if ((pad_now & GE_BTN_SELECT) && !(pad_prev & GE_BTN_SELECT) && !(pad_now & GE_BTN_START)) overlay ^= 1;
        if (overlay && (frames & 7) == 0) {                          /* refresh the on-screen numbers (SELECT toggles them) */
            ema_step += ((int)f.step - ema_step) / 8; ema_draw += ((int)f.draw - ema_draw) / 8; ema_gs += ((int)f.gs - ema_gs) / 8;
            snprintf(ov_line[0], sizeof ov_line[0], "S %d.%d D %d.%d GS %d.%d ms I %d", ema_step / 1000, ema_step / 100 % 10, ema_draw / 1000, ema_draw / 100 % 10, ema_gs / 1000, ema_gs / 100 % 10, f.inst);
            snprintf(ov_line[1], sizeof ov_line[1], "%s %.1ffps late %u", gm_room_cur >= 0 ? gm_rooms[gm_room_cur].name : "?", fps_now, late);
        }
        if (f.step + f.draw > step_ms * 1000u * 3 / 2) {          /* slow frame: more than 1.5 game steps */
            slow++;
            if (slow <= 40) ge_log("slow frame %u: room %s step %u us draw %u us (gs wait %u us) inst %d", frames, gm_room_cur >= 0 ? gm_rooms[gm_room_cur].name : "?", f.step, f.draw, f.gs, f.inst);
        }
        if (gm_room_cur != cur_room) {                            /* room changed during this step: log the room we left and the cost of the switch */
            log_room_summary("left", cur_room, &room, ge_time_ms() - room_t0, rm_u);
            cur_room = gm_room_cur;
            memset(&room, 0, sizeof room);
            room_t0 = ge_time_ms();
            ge_gfx_stats(&rm_u[0], &rm_u[1], &rm_u[2], &rm_u[3]);
        }
        englog_poll(ge_time_ms());
        if (ge_time_ms() - t_log >= 5000) {
            unsigned el = ge_time_ms() - t_log;
            fps_now = frames * 1000.0f / el;
            unsigned hits = ge_pack_cache_hits(p), tex[4];
            ge_gfx_stats(&tex[0], &tex[1], &tex[2], &tex[3]);
            if (tex[0] - prev_up >= 100)
                ge_log("texture window: %.1f fps, %u uploads, %u RAM hits", fps_now,
                       tex[0] - prev_up, hits - cache_hits);
            prev_up = tex[0];
            cache_hits = hits;
#ifdef GM_PROFILE
            ge_log("fps %.1f (%u frames, %u late, %u slow total) room %s inst %d peak %u heap %d | step avg %u max %u us | draw avg %u max %u us | gs wait avg %u max %u us",
                   fps_now, win.n, late, slow, gm_room_cur >= 0 ? gm_rooms[gm_room_cur].name : "?", f.inst, win.inst_max, heap_used(),
                   win.n ? win.step_sum / win.n : 0, win.step_max, win.n ? win.draw_sum / win.n : 0, win.draw_max, win.n ? win.gs_sum / win.n : 0, win.gs_max);
            gm_prof_dump(prof_out);
            gm_prof_step_dump(step_out, count_out);
            unsigned st[4]; ge_gfx_stats(&st[0], &st[1], &st[2], &st[3]);
            ge_log("  textures: +%u uploads +%u evictions +%u KB +%u cache hits", st[0] - us_u[0], st[1] - us_u[1], (st[2] - us_u[2]) / 1024, st[3] - us_u[3]);
            memcpy(us_u, st, sizeof us_u);
            memset(&win, 0, sizeof win);
#endif
            frames = 0; late = 0; t_log = ge_time_ms();
        }
    }
#ifdef GM_PROFILE
    if (win.n) {
        ge_log("profile tail: %u frames peak %u step %u draw %u gs %u us/frame",
               win.n, win.inst_max, win.step_sum / win.n, win.draw_sum / win.n, win.gs_sum / win.n);
        gm_prof_dump(prof_out);
        gm_prof_step_dump(step_out, count_out);
    }
#endif
    log_room_summary("final", cur_room, &room, ge_time_ms() - room_t0, rm_u);
    ge_log("exit: %u frames in last window, %u slow frames in total", frames, slow);
    int drained = englog_finish();
#ifdef GM_DEVLINK
    devlink_finish();
#endif
    ge_input_shutdown();
    if (drained == 0) ge_io_shutdown(); /* Never unmount under a pending append. */
    return 0;
}
