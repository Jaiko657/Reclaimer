#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif

#include "engine/services/effects/fx_anim_library.h"
#include "engine/core/logger/logger.h"
#include "engine/utils/dynarray.h"

#include <stdlib.h>
#include <strings.h>

typedef struct {
    char* id;
    fx_sprite_anim_desc_t desc;
} fx_anim_entry_t;

static DA(fx_anim_entry_t) g_lib = {0};

static fx_sprite_anim_desc_t* find_desc_mut(const char* id)
{
    if (!id || !id[0]) return NULL;
    for (size_t i = 0; i < g_lib.size; ++i) {
        if (strcasecmp(g_lib.data[i].id, id) == 0) {
            return &g_lib.data[i].desc;
        }
    }
    return NULL;
}

void fx_anim_library_init(void)
{
    fx_anim_library_shutdown();
}

void fx_anim_library_shutdown(void)
{
    for (size_t i = 0; i < g_lib.size; ++i) {
        free(g_lib.data[i].id);
        g_lib.data[i].id = NULL;
    }
    DA_FREE(&g_lib);
}

bool fx_anim_library_register(const char* id, const fx_sprite_anim_desc_t* template_desc)
{
    if (!id || !id[0] || !template_desc) {
        LOGC(LOGCAT_REND, LOG_LVL_WARN, "fx_anim_library_register: bad args");
        return false;
    }
    if (find_desc_mut(id)) {
        LOGC(LOGCAT_REND, LOG_LVL_WARN, "fx_anim_library_register: duplicate id '%s'", id);
        return false;
    }

    char* id_copy = strdup(id);
    if (!id_copy) {
        LOGC(LOGCAT_REND, LOG_LVL_ERROR, "fx_anim_library_register: strdup failed");
        return false;
    }

    fx_anim_entry_t e = {
        .id = id_copy,
        .desc = *template_desc,
    };
    e.desc.pos = (gfx_vec2){ 0.0f, 0.0f };

    DA_APPEND(&g_lib, e);
    return true;
}

bool fx_anim_library_spawn(const char* id, gfx_vec2 pos)
{
    fx_sprite_anim_desc_t* t = find_desc_mut(id);
    if (!t) {
        return false;
    }

    fx_sprite_anim_desc_t inst = *t;
    inst.pos = pos;
    return fx_sprite_anim_spawn(&inst);
}

bool fx_anim_library_has(const char* id)
{
    return find_desc_mut(id) != NULL;
}

size_t fx_anim_library_count(void)
{
    return g_lib.size;
}
