#pragma once

#include <stdbool.h>

/* Parse one preset file and register with fx_anim_library.
 * Root may be <fx_sprite_anim id="..."> (single effect) or
 * <fx_sprite_anim_group name="..."> (or id="...") with <variation weight="..."> children. */
bool fx_preset_xml_load_and_register(const char* path);
