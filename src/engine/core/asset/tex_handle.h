#pragma once

#include <stdint.h>

typedef struct { uint32_t idx, gen; } tex_handle_t;

/* Must not alias a live slot (asset uses idx >= MAX_TEX as invalid). Never use {0,0} for "none":
 * that is a valid handle for the first loaded texture — failed acquires used to return {0,0} and
 * later matched whatever loaded into slot 0 (e.g. tileset). */
#define TEX_HANDLE_INVALID ((tex_handle_t){ .idx = UINT32_MAX, .gen = 0u })
