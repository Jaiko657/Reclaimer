#pragma once

typedef struct {
    char seed[17]; // already sanitized, null-terminated, 16 chars max
    int  level_num;
} map_gen_params_t;

// Returns a heap-allocated TMX string. Caller must free().
// Returns NULL on error.
char* map_gen_generate(const map_gen_params_t* params);
