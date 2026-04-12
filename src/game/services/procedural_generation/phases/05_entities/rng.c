// Mulberry32 PRNG used by the entity-placement phase.
#include "internal.h"

#include <stdint.h>

void placement_rng_init(PlacementRng *r, uint32_t seed) {
    r->state = seed;
    if (r->state == 0) r->state = 0xdeadbeefu;
}

static inline uint32_t imul32(uint32_t a, uint32_t b) {
    // Low 32 bits of a*b — explicit 32-bit wraparound on the multiply.
    return (uint32_t)((uint64_t)a * (uint64_t)b);
}

double placement_rng_next(PlacementRng *r) {
    uint32_t a = (uint32_t)(r->state + 0x6d2b79f5u);
    uint32_t t = a;
    t = imul32(t ^ (t >> 15), t | 1u);
    t ^= (uint32_t)(t + imul32(t ^ (t >> 7), t | 61u));
    r->state = a;
    return (double)((uint32_t)(t ^ (t >> 14))) / 4294967296.0;
}
