#ifndef GE_TRIG_H
#define GE_TRIG_H
#include <math.h>
#include <stdint.h>
#include <string.h>

/* Segmented effects reuse angles across several draws and frames. Match
 * exact argument bits (including signed zero), never quantize the angle. */
typedef struct { uint32_t bits; float value; } ge_trig_entry_t;
static inline float ge_cached_trig(float x, int cosine)
{
    static ge_trig_entry_t table[2][256];
    uint32_t bits;
    memcpy(&bits, &x, sizeof bits);
    if (!bits) return cosine ? 1.0f : 0.0f;
    ge_trig_entry_t *e = &table[cosine][(bits * 2654435761u) >> 24];
    if (e->bits != bits) {
        e->bits = bits;
        e->value = cosine ? cosf(x) : sinf(x);
    }
    return e->value;
}
#endif
