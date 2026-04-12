// Seedable FNV-1a string hash + mulberry32 RNG used across the proc-gen
// pipeline. Same seed → same sequence.
#ifndef LIB_RNG_H
#define LIB_RNG_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

uint32_t hash_string_to_seed(const char *s);

// One mulberry32 step. Advances state and, if value_out is non-NULL, writes a
// double in [0, 1).
uint32_t rng_next(uint32_t state, double *value_out);

// Inclusive random integer in [min, max_inclusive]; advances *state in place.
int rng_next_int(uint32_t *state, int min, int max_inclusive);

#include <stdbool.h>
// Each helper consumes exactly one rng_next() step.
bool   rng_chance(uint32_t *state, double p);
size_t rng_choice_index(uint32_t *state, size_t n);

#ifdef __cplusplus
}
#endif

#endif // LIB_RNG_H
