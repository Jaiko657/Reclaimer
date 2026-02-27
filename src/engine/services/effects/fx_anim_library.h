#pragma once

#include <stdbool.h>
#include <stddef.h>
#include "engine/core/gfx/gfx.h"
#include "engine/services/effects/effects.h"

void fx_anim_library_init(void);
void fx_anim_library_shutdown(void);

/* Register a one-shot sprite animation preset. id is copied (strdup). Duplicate ids fail.
 * template_desc->pos is ignored; spawn supplies world position. texture_path must remain
 * valid for the process lifetime (typically a string literal). */
bool fx_anim_library_register(const char* id, const fx_sprite_anim_desc_t* template_desc);

bool fx_anim_library_spawn(const char* id, gfx_vec2 pos);
bool fx_anim_library_has(const char* id);

size_t fx_anim_library_count(void);
