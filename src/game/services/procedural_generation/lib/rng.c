#include "rng.h"

#include <stddef.h>

// FNV-1a (32-bit). Hash bytes of `s` into a uint32 seed using offset
// 2166136261 and prime 16777619, with explicit 32-bit wrap on the multiply.
uint32_t hash_string_to_seed(const char *s) {
    uint32_t h = 2166136261u;
    if (!s) return h;
    for (const unsigned char *p = (const unsigned char *)s; *p; ++p) {
        h ^= (uint32_t)(*p);
        h = (uint32_t)((uint64_t)h * 16777619u);
    }
    return h;
}

uint32_t rng_next(uint32_t state, double *value_out) {
    uint32_t a = state + 0x6d2b79f5u;
    uint32_t t = a;

    uint32_t x = t ^ (t >> 15);
    t = x * (t | 1u);

    uint32_t y = t ^ (t >> 7);
    uint32_t m = y * (t | 61u);
    t ^= t + m;

    uint32_t out = t ^ (t >> 14);
    if (value_out) {
        *value_out = (double)out / 4294967296.0; // 2^32
    }
    return a;
}

int rng_next_int(uint32_t *state, int min, int max_inclusive) {
    if (!state) return min;
    double v = 0.0;
    *state = rng_next(*state, &v);
    int span = max_inclusive - min + 1;
    if (span <= 0) return min;
    int n = min + (int)(v * (double)span);
    if (n < min) n = min;
    if (n > max_inclusive) n = max_inclusive;
    return n;
}

bool rng_chance(uint32_t *state, double p) {
    if (!state) return false;
    double v = 0.0;
    *state = rng_next(*state, &v);
    return v < p;
}

size_t rng_choice_index(uint32_t *state, size_t n) {
    if (!state || n == 0) return 0;
    double v = 0.0;
    *state = rng_next(*state, &v);
    size_t idx = (size_t)(v * (double)n);
    return idx % n;
}
