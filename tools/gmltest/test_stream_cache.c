/* Standalone host test, no game assets required.
 * cc -Iengine/include -ffunction-sections -Wl,--gc-sections tools/gmltest/test_stream_cache.c -lm -o /tmp/test_stream_cache */
#include <assert.h>
#include "../../engine/core/room.c"

static int fail_read, fail_alloc, reads;
void ge_io_free(void *p) { free(p); }
void *ge_io_alloc(int size) { return fail_alloc ? NULL : aligned_alloc(64, (size + 63) & ~63); }
int ge_io_pread(ge_file_t *f, unsigned off, void *buf, int len)
{
    (void)f;
    assert(!((uintptr_t)buf & 63));
    reads++;
    memset(buf, off, len);
    return fail_read ? -1 : len;
}

static int load(ge_pack_t *pack, unsigned id)
{
    ldr_t loader = {pack, id};
    const void *pal, *pixels;
    if (asset_load(&loader, &pal, &pixels)) return -1;
    assert(*(const unsigned char *)pal == id + 1);
    assert((const char *)pixels == (const char *)pal + 16);
    assert(((const unsigned char *)pixels)[pack->a[id].data_len - 1] == id + 1);
    return 0;
}

int main(void)
{
    ass_t assets[4] = {0};
    for (unsigned i = 0; i < 4; i++) {
        assets[i].off = i + 1;
        assets[i].clut_len = 16;
        assets[i].data_len = i == 3 ? 256 : 64;
    }
    ge_pack_t p = {.a = assets, .stage = ge_io_alloc(272)};
    assert(!load(&p, 0) && reads == 1);
    assert(!ge_pack_enable_cache(&p, 256));
    assert(!load(&p, 0) && !load(&p, 1) && reads == 3);
    assert(!load(&p, 3) && !load(&p, 0) && reads == 4);
    fail_read = 1;
    assert(load(&p, 2) == -1);
    fail_read = 0;
    assert(!load(&p, 1) && reads == 5);
    assert(!load(&p, 0) && reads == 6);
    assert(!load(&p, 2) && reads == 7);
    assert(ge_pack_cache_hits(&p) == 2);
    /* Large frames are isolated from the small cache and expire on room exit. */
    free(p.stage);
    assets[3].data_len = 82064;
    p.stage = ge_io_alloc(82080);
    uint32_t ids[] = {0, 3};
    ge_pack_set_room_cache_limit(&p, 65536);
    assert(!room_cache_create(&p, ids, 2));
    ge_pack_set_room_cache_limit(&p, 100000);
    fail_alloc = 1;
    assert(!room_cache_create(&p, ids, 2));
    assert(!load(&p, 3) && reads == 8);
    fail_alloc = 0;
    room_cache_t *room = room_cache_create(&p, ids, 2);
    assert(room && room->count == 1 && !room_cache_create(&p, ids, 2));
    fail_read = 1;
    assert(load(&p, 3) == -1);
    fail_read = 0;
    assert(!load(&p, 3) && reads == 10);
    assert(!load(&p, 3) && !load(&p, 2) && reads == 10);
    room_cache_free(room);
    assert(!p.large && !load(&p, 3) && reads == 11);
    free(p.stage);
    free(p.cache.data);
    puts("stream cache checks passed");
}
