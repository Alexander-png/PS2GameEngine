/* Standalone host test. From repository root:
   cc -Iengine/include tools/gmltest/collision_events.c engine/core/gml_coll.c -lm -o /tmp/collision_events && /tmp/collision_events */
#include <assert.h>
#include <stdio.h>
#include "gml/gml_rt.h"

enum { SOURCE, CHILD, TARGET, DERIVED, OTHER };
static const gm_objevent event = {EV_COLLISION, TARGET, NULL};
const gm_objdef gm_objs[] = {
    {.parent=-1, .nevents=1, .events=&event},
    {.parent=SOURCE, .nevents=1, .events=&event},
    {.parent=-1}, {.parent=TARGET}, {.parent=-1}
};
const int gm_nobjs = 5, gm_nsprites = 3;
static const unsigned char pixels[] = {0x80, 0x00};
const gm_spritedef gm_sprites[] = {
    {.w=1, .h=1},
    {.w=33, .h=24, .left=3, .right=29, .top=1, .bottom=22},
    {.w=2, .h=2, .right=1, .bottom=1, .mask=pixels}
};
unsigned inst_epoch = 1;
static gm_inst pool[64], *slots[64], *grown[64], **list;
static int count, checks, hits, order[128], scenario;

gm_inst **gm_inst_list(int *n) { *n = count; return list; }
int gm_obj_isa(int obj, int target)
{
    checks++;
    return obj == target || gm_objs[obj].parent == target;
}

void gm_run_event_for(gm_inst *i, int obj, int type, int sub, gm_inst *other)
{
    assert(obj == i->obj && type == EV_COLLISION && sub == TARGET);
    order[hits++] = other - pool;
    if (hits != 1) return;
    if (scenario == 1) {
        pool[3].obj = OTHER;
        pool[4].obj = TARGET;
        inst_epoch++;
    } else if (scenario == 2) {
        pool[3].dead = 1;
        pool[4].x = 10;
    } else if (scenario == 4) {
        i->dead = 1;
    } else if (scenario == 3) {
        for (int k = 0; k < count; k++) grown[k] = slots[k];
        list = grown;
        list[count++] = &pool[5];
        slots[3] = &pool[4]; /* old storage is no longer valid */
    }
}

static void setup(int mode, int n, int sources)
{
    scenario = mode; count = n; checks = hits = 0; list = slots;
    for (int k = 0; k < 64; k++) {
        slots[k] = &pool[k];
        pool[k] = (gm_inst){.obj=k < sources ? CHILD : DERIVED, .image_xscale=1, .image_yscale=1};
    }
}

static void rotated_collisions(void)
{
    setup(0, 2, 1);
    gm_inst *a = slots[0], *b = slots[1];
    a->mask = 1;
    a->x = a->y = 100;
    a->image_xscale = a->image_yscale = 2;
    a->image_angle = 180;
    gm_real_t l, t, r, bottom;
    assert(gm_inst_bbox(a, &l, &t, &r, &bottom));
    assert(l == 106 && r == 159 && t == 102 && bottom == 145);
    b->x = 133; b->y = 124;
    assert(gm_collision_events() == 1);
    gm_set_rotated_collision_source(SOURCE); /* No inheritance. */
    assert(gm_collision_events() == 1);
    gm_set_rotated_collision_source(CHILD);
    assert(gm_collision_events() == 0);
    /* Room boundaries and queries retain the original mask. */
    assert(gm_collide_rect(NULL, 133, 124, 133, 124, CHILD, 0) == a);
    b->x = 67; b->y = 76;
    assert(gm_collision_events() == 1);

    /* Rotate a separate precise mask and mirror it around the pivot. */
    a->mask = 2;
    a->image_angle = 90;
    b->x = 101; b->y = 99;
    assert(gm_collision_events() == 1);
    b->x = 103;
    assert(gm_collision_events() == 0);
    a->image_xscale = -2;
    b->x = b->y = 101;
    assert(gm_collision_events() == 1);
    a->image_angle = -45;
    b->x = 98; b->y = 100;
    assert(gm_collision_events() == 1);
    b->x = 95;
    assert(gm_collision_events() == 0);
    gm_set_rotated_collision_source(-1);
}

int main(void)
{
    rotated_collisions();
    setup(0, 14, 2);
    assert(gm_collision_events() == 24);
    for (int k = 0; k < 24; k++) assert(order[k] == 2 + k % 12);
    setup(1, 5, 2);
    pool[4].obj = OTHER;
    assert(gm_collision_events() == 4);
    assert(order[0] == 2 && order[1] == 4 && order[2] == 2 && order[3] == 4);
    setup(2, 5, 2);
    assert(gm_collision_events() == 2 && order[0] == 2 && order[1] == 2);
    setup(0, 48, 47);
    assert(gm_collision_events() == 47);
    assert(checks <= 2 * count); /* shared target should require only one list scan */
    setup(3, 4, 2);
    assert(gm_collision_events() == 4 && order[1] == 3 && order[3] == 3);
    setup(4, 5, 2);
    assert(gm_collision_events() == 4 && order[1] == 2 && order[3] == 4);
    setup(0, 48, 48);
    assert(gm_collision_events() == 0 && checks <= 2 * count);
    puts("collision events passed");
}
