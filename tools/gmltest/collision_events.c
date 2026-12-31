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
const int gm_nobjs = 5, gm_nsprites = 1;
const gm_spritedef gm_sprites[] = {{.w=1, .h=1}};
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

int main(void)
{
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
