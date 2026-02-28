#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif

#include "engine/services/effects/fx_anim_library.h"
#include "engine/services/effects/fx_preset_xml.h"
#include "engine/core/logger/logger.h"
#include "engine/utils/dynarray.h"

#include <dirent.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

typedef struct {
    float weight;
    char* texture_path_owned;
    fx_sprite_anim_desc_t desc;
} fx_anim_variation_storage_t;

typedef struct {
    char* id;
    fx_anim_variation_storage_t* variations;
    size_t variation_count;
} fx_anim_entry_t;

static DA(fx_anim_entry_t) g_lib = {0};

static uint32_t s_fx_rng;

static void fx_rng_reseed(void)
{
    uintptr_t a = (uintptr_t)&g_lib;
    uintptr_t b = (uintptr_t)&s_fx_rng;
    uint32_t x = (uint32_t)(a ^ (a >> 32) ^ b ^ (b >> 17));
    if (x == 0u) {
        x = 0xC0FFEEu;
    }
    s_fx_rng = x;
}

static float fx_rng_unit(void)
{
    uint32_t x = s_fx_rng;
    x ^= x << 13u;
    x ^= x >> 17u;
    x ^= x << 5u;
    s_fx_rng = x;
    return (float)(x & 0xffffffu) * (1.0f / 16777216.0f);
}

static fx_anim_entry_t* find_entry_mut(const char* id)
{
    if (!id || !id[0]) return NULL;
    for (size_t i = 0; i < g_lib.size; ++i) {
        if (strcasecmp(g_lib.data[i].id, id) == 0) {
            return &g_lib.data[i];
        }
    }
    return NULL;
}

static size_t pick_variation_index(const fx_anim_entry_t* e)
{
    if (!e || e->variation_count == 0) return 0;
    if (e->variation_count == 1) return 0;

    float sum = 0.0f;
    for (size_t i = 0; i < e->variation_count; ++i) {
        sum += e->variations[i].weight;
    }
    if (sum <= 0.0f) return 0;

    float r = fx_rng_unit() * sum;
    for (size_t i = 0; i < e->variation_count; ++i) {
        r -= e->variations[i].weight;
        if (r <= 0.0f) return i;
    }
    return e->variation_count - 1u;
}

void fx_anim_library_init(void)
{
    fx_anim_library_shutdown();
    fx_rng_reseed();
}

void fx_anim_library_shutdown(void)
{
    for (size_t i = 0; i < g_lib.size; ++i) {
        free(g_lib.data[i].id);
        g_lib.data[i].id = NULL;
        for (size_t j = 0; j < g_lib.data[i].variation_count; ++j) {
            free(g_lib.data[i].variations[j].texture_path_owned);
            g_lib.data[i].variations[j].texture_path_owned = NULL;
        }
        free(g_lib.data[i].variations);
        g_lib.data[i].variations = NULL;
        g_lib.data[i].variation_count = 0;
    }
    DA_FREE(&g_lib);
}

bool fx_anim_library_register_variations(const char* id, const fx_anim_library_variation_t* vars, size_t count)
{
    if (!id || !id[0] || !vars || count == 0) {
        LOGC(LOGCAT_REND, LOG_LVL_WARN, "fx_anim_library_register_variations: bad args");
        return false;
    }
    if (find_entry_mut(id)) {
        LOGC(LOGCAT_REND, LOG_LVL_WARN, "fx_anim_library_register_variations: duplicate id '%s'", id);
        return false;
    }

    fx_anim_variation_storage_t* vstor = (fx_anim_variation_storage_t*)calloc(count, sizeof(fx_anim_variation_storage_t));
    if (!vstor) {
        LOGC(LOGCAT_REND, LOG_LVL_ERROR, "fx_anim_library_register_variations: calloc failed");
        return false;
    }

    char* id_copy = strdup(id);
    if (!id_copy) {
        LOGC(LOGCAT_REND, LOG_LVL_ERROR, "fx_anim_library_register_variations: strdup id failed");
        free(vstor);
        return false;
    }

    for (size_t i = 0; i < count; ++i) {
        if (vars[i].weight <= 0.0f) {
            LOGC(LOGCAT_REND, LOG_LVL_WARN, "fx_anim_library_register_variations: weight must be > 0");
            goto fail;
        }

        const fx_sprite_anim_desc_t* td = &vars[i].desc;
        if (td->frame_w <= 0 || td->frame_h <= 0 || td->frame_count <= 0 || td->fps <= 0.0f) {
            LOGC(LOGCAT_REND, LOG_LVL_WARN, "fx_anim_library_register_variations: invalid frame/fps");
            goto fail;
        }

        if (!td->use_existing_texture) {
            if (!td->texture_path || !td->texture_path[0]) {
                LOGC(LOGCAT_REND, LOG_LVL_WARN, "fx_anim_library_register_variations: missing texture_path");
                goto fail;
            }
        }

        vstor[i].weight = vars[i].weight;
        vstor[i].desc = *td;
        vstor[i].desc.pos = (gfx_vec2){ 0.0f, 0.0f };
        vstor[i].texture_path_owned = NULL;

        if (!td->use_existing_texture && td->texture_path && td->texture_path[0]) {
            vstor[i].texture_path_owned = strdup(td->texture_path);
            if (!vstor[i].texture_path_owned) {
                LOGC(LOGCAT_REND, LOG_LVL_ERROR, "fx_anim_library_register_variations: strdup texture failed");
                goto fail;
            }
            vstor[i].desc.texture_path = vstor[i].texture_path_owned;
        }
    }

    fx_anim_entry_t e = {
        .id = id_copy,
        .variations = vstor,
        .variation_count = count,
    };
    DA_APPEND(&g_lib, e);
    return true;

fail:
    for (size_t j = 0; j < count; ++j) {
        free(vstor[j].texture_path_owned);
    }
    free(vstor);
    free(id_copy);
    return false;
}

bool fx_anim_library_register(const char* id, const fx_sprite_anim_desc_t* template_desc)
{
    if (!template_desc) return false;
    fx_anim_library_variation_t one = {
        .weight = 1.0f,
        .desc = *template_desc,
    };
    return fx_anim_library_register_variations(id, &one, 1u);
}

bool fx_anim_library_spawn(const char* id, gfx_vec2 pos)
{
    fx_anim_entry_t* e = find_entry_mut(id);
    if (!e || e->variation_count == 0) {
        return false;
    }

    size_t idx = pick_variation_index(e);
    fx_sprite_anim_desc_t inst = e->variations[idx].desc;
    inst.pos = pos;
    return fx_sprite_anim_spawn(&inst);
}

bool fx_anim_library_has(const char* id)
{
    return find_entry_mut(id) != NULL;
}

size_t fx_anim_library_count(void)
{
    return g_lib.size;
}

static bool str_ends_with_ci(const char* s, const char* suf)
{
    if (!s || !suf) return false;
    size_t ns = strlen(s);
    size_t nu = strlen(suf);
    if (nu > ns) return false;
    return strcasecmp(s + (ns - nu), suf) == 0;
}

bool fx_anim_library_load_presets_dir(const char* dir_path)
{
    if (!dir_path || !dir_path[0]) {
        LOGC(LOGCAT_REND, LOG_LVL_WARN, "fx_anim_library_load_presets_dir: empty path");
        return false;
    }

    DIR* d = opendir(dir_path);
    if (!d) {
        LOGC(LOGCAT_REND, LOG_LVL_WARN, "fx_anim_library_load_presets_dir: cannot open '%s'", dir_path);
        return false;
    }

    bool all_ok = true;
    struct dirent* ent;
    while ((ent = readdir(d)) != NULL) {
        const char* name = ent->d_name;
        if (!name || name[0] == '.') continue;

#if defined(DT_REG) && defined(DT_UNKNOWN)
        if (ent->d_type != DT_REG && ent->d_type != DT_UNKNOWN) continue;
#endif
        if (!str_ends_with_ci(name, ".xml")) continue;

        char path[1024];
        int n = snprintf(path, sizeof(path), "%s/%s", dir_path, name);
        if (n < 0 || (size_t)n >= sizeof(path)) {
            LOGC(LOGCAT_REND, LOG_LVL_WARN, "fx_anim_library_load_presets_dir: path too long for '%s'", name);
            continue;
        }

#if defined(S_ISREG)
        struct stat st;
        if (stat(path, &st) != 0 || !S_ISREG(st.st_mode)) continue;
#endif

        if (!fx_preset_xml_load_and_register(path)) {
            LOGC(LOGCAT_REND, LOG_LVL_ERROR, "fx_anim_library_load_presets_dir: failed '%s'", path);
            all_ok = false;
        }
    }

    closedir(d);
    return all_ok;
}
