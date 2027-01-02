/* Link with Undertale host harness objects except main.o. No pack needed.
 * Exercise the converted object's own save, restore and Outside events. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "gml/gml_rt.h"

static int eye, memory;

static gm_inst *shot(int x)
{
    gm_inst *i = gm_instance_create(x, 100, eye);
    assert(i);
    gm_set(i, memory, gm_real(1));
    i->hspeed = 4;
    return i;
}

int main(void)
{
    gm_init();
    for (gm_room_cur = 0; gm_room_cur < gm_nrooms; gm_room_cur++)
        if (!strcmp(gm_rooms[gm_room_cur].name, "room_floweyx")) break;
    assert(gm_nrooms > gm_room_cur && gm_rooms[gm_room_cur].w == 640);
    eye = gm_find_object("obj_eyeshot_a");
    memory = gm_vid("memorymode");
    assert(eye >= 0 && memory >= 0);
    gm_sleep_condition rule[] = {{gm_vid("active"), 0}, {memory, 1}, {gm_vid("saved"), 0}};
    assert(rule[0].vid >= 0 && rule[2].vid >= 0);
    gm_sleep_outside(eye, rule, 3);

    gm_inst *a = shot(800), *b = shot(800), *c = shot(800), *saved = shot(100);
    gm_run_event(saved, EV_OTHER, EVO_USER0 + 4);
    saved->x = 800;
    gm_step();
    assert(a->dormant && b->dormant && c->dormant && !saved->dormant);
    assert(!a->visible && !saved->visible && gm_instance_count(eye) == 4);
    assert(gm_instance_by_id(a->id) == a && gm_instance_nth(eye, 1) == b);
    gm_real_t x = a->x;
    gm_step();
    assert(a->x == x && saved->x > x);
    gm_run_event(saved, EV_OTHER, EVO_USER0 + 5);
    assert(saved->visible && saved->x == 100 && !saved->dead);
    gm_run_event(a, EV_OTHER, EVO_USER0 + 4);
    gm_run_event(b, EV_OTHER, EVO_USER0 + 5);
    assert(a->dead && b->dead);
    gm_set(c, memory, gm_real(0));
    assert(!c->dormant);
    gm_step();
    assert(gm_instance_count(eye) == 1 && gm_obj1(eye) == saved);
    puts("retained projectile checks passed");
    return 0;
}
