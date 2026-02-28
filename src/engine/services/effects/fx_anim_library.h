#pragma once

#include <stdbool.h>
#include <stddef.h>
#include "engine/core/gfx/gfx.h"
#include "engine/services/effects/effects.h"

void fx_anim_library_init(void);
void fx_anim_library_shutdown(void);

/* One weighted variant. desc->pos is ignored; spawn supplies world position.
 * texture_path must remain valid until register returns (then library owns a copy). */
typedef struct {
    float weight;
    fx_sprite_anim_desc_t desc;
} fx_anim_library_variation_t;

/* Register a preset with one or more weighted variations (weights are relative, e.g. 60 vs 40).
 * On spawn, one variation is chosen at random proportional to weight. */
bool fx_anim_library_register_variations(const char* id, const fx_anim_library_variation_t* vars, size_t count);

/* Same as register_variations with a single variant of weight 1. */
bool fx_anim_library_register(const char* id, const fx_sprite_anim_desc_t* template_desc);

bool fx_anim_library_spawn(const char* id, gfx_vec2 pos);
bool fx_anim_library_has(const char* id);

size_t fx_anim_library_count(void);

/* Load every *.xml in dir (non-recursive) via fx_preset_xml. Returns false if dir cannot be opened. */
bool fx_anim_library_load_presets_dir(const char* dir_path);
