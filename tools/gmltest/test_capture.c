/* Link with the graphics harness objects except main.o. Uses no game assets. */
#include <assert.h>
#include <stdio.h>
#include "gml/gml_rt.h"
#include "ge/gfx.h"
#include "ge/room.h"

void gml_draw_init(ge_pack_t *p);

GMB(sprite_create_from_surface);
GMB(sprite_delete);
GMB(draw_sprite_ext);
GMB(sprite_get_xoffset);
GMB(sprite_get_yoffset);
void ge_gfx_host_dump(const char *path);

static void check_background(const char *path)
{
    int vid = gm_vid("background_color");
    assert(vid >= 0);
    gml_draw_init(NULL);
    gm_inst actor = {0};
    gm_set(&actor, vid, gm_real(0x123456));
    gm_hk.draw_begin();
    ge_gfx_frame_end();  /* No pack to release in this test. */
    ge_gfx_host_dump(path);
    FILE *f = fopen(path, "rb");
    assert(f);
    char line[64];
    for (int i = 0; i < 3; i++) assert(fgets(line, sizeof line, f));
    assert(fgetc(f) == 0x56 && fgetc(f) == 0x34 && fgetc(f) == 0x12);
    fclose(f);
    gm_hk.room_end(0);
    assert(gm_get(gm_global_inst, vid).t == GM_UNDEF);
}

static void check_capture(const char *path, int x, int y, int w, int h, int ox, int oy)
{
    /* A white frame covered by black after capture, then restored around the given pivot. */
    ge_gfx_frame_begin(0xffffff);
    gm_val src[] = {gm_real(0), gm_real(x), gm_real(y), gm_real(w), gm_real(h),
                    gm_real(0), gm_real(0), gm_real(ox), gm_real(oy)};
    gm_val id = gmb_sprite_create_from_surface(NULL, NULL, 9, src);
    gm_inst actor = {.sprite = gm_to_int(id), .image_xscale = 1, .image_yscale = 1};
    assert(actor.sprite >= GM_CAPTURE_BASE);
    assert(gm_to_int(gm_get(&actor, gm_vid("sprite_width"))) == w);
    assert(gm_to_int(gm_get(&actor, gm_vid("sprite_height"))) == h);
    assert(gm_to_int(gmb_sprite_get_xoffset(NULL, NULL, 1, &id)) == ox);
    assert(gm_to_int(gmb_sprite_get_yoffset(NULL, NULL, 1, &id)) == oy);
    float px[] = {0, 640, 0, 640}, py[] = {0, 0, 480, 480};
    ge_gfx_flat(0, px, py, 4, 0xff000000);
    gm_val draw[] = {id, gm_real(0), gm_real(x + ox), gm_real(y + oy), gm_real(1),
                     gm_real(1), gm_real(0), gm_real(0xffffff), gm_real(1)};
    gmb_draw_sprite_ext(NULL, NULL, 9, draw);
    ge_gfx_frame_end();
    ge_gfx_host_dump(path);
    FILE *f = fopen(path, "rb");
    assert(f);
    char line[64];
    for (int i = 0; i < 3; i++) assert(fgets(line, sizeof line, f));
    for (int j = 0; j < 480; j++) for (int i = 0; i < 640; i++) {
        int expected = i >= x && i < x + w && j >= y && j < y + h ? 255 : 0;
        for (int c = 0; c < 3; c++) assert(fgetc(f) == expected);
    }
    fclose(f);
    gmb_sprite_delete(NULL, NULL, 1, &id);
    assert(!gm_sprite_info(actor.sprite));
}

int main(int argc, char **argv)
{
    assert(argc == 2);
    gm_init();
    assert(ge_gfx_init(640, 480) == 0);
    ge_gfx_set_view(640, 480);
    check_capture(argv[1], 120, 200, 392, 248, 196, 124);
    check_capture(argv[1], -10, -20, 200, 180, 90, 60);
    check_capture(argv[1], 444, 352, 240, 160, 40, 100);
    check_capture(argv[1], 0, 0, 640, 480, 320, 240);
    check_capture(argv[1], 10, 10, 40, 60, 0, 0);
    check_background(argv[1]);
    puts("capture and background checks passed");
    return 0;
}
