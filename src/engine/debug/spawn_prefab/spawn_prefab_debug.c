#include "engine/debug/spawn_prefab/spawn_prefab_debug.h"

#if DEBUG_BUILD

#include "engine/debug/debug_commands/debug_command_registry.h"
#include "engine/prefab/loading/pf_loading.h"
#include "engine/tiled/tiled_types.h"
#include "engine/ecs/ecs.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char* dup_range(const char* s, size_t n)
{
    char* out = (char*)malloc(n + 1);
    if (!out) return NULL;
    memcpy(out, s, n);
    out[n] = '\0';
    return out;
}

static bool is_key_char(char c)
{
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')
        || (c >= '0' && c <= '9') || c == '_' || c == '.';
}

static void free_obj_props(tiled_object_t* obj)
{
    if (!obj || !obj->properties) return;
    for (size_t i = 0; i < obj->property_count; ++i) {
        free(obj->properties[i].name);
        free(obj->properties[i].type);
        free(obj->properties[i].value);
    }
    free(obj->properties);
    obj->properties = NULL;
    obj->property_count = 0;
}

static bool append_prop(tiled_object_t* obj, const char* key, size_t klen,
                        const char* val, size_t vlen)
{
    size_t idx = obj->property_count;
    tiled_property_t* tmp = (tiled_property_t*)realloc(
        obj->properties, (idx + 1) * sizeof(tiled_property_t));
    if (!tmp) return false;
    obj->properties = tmp;

    char* nk = dup_range(key, klen);
    char* nv = dup_range(val, vlen);
    char* nt = dup_range("string", 6);
    if (!nk || !nv || !nt) {
        free(nk); free(nv); free(nt);
        return false;
    }
    obj->properties[idx].name = nk;
    obj->properties[idx].value = nv;
    obj->properties[idx].type = nt;
    obj->property_count = idx + 1;
    return true;
}

static void handle_run_spawn_prefab(const char* args)
{
    const char* p = skip_ws(args ? args : "");
    if (!*p) {
        dbgcmd_replyf("usage: run spawn_prefab <path.ent> [key(value) ...]\n");
        dbgcmd_replyf("  special: pos(x,y) sets spawn position\n");
        return;
    }

    const char* path_start = p;
    while (*p && !isspace((unsigned char)*p)) ++p;
    size_t path_len = (size_t)(p - path_start);
    char* path = dup_range(path_start, path_len);
    if (!path) {
        dbgcmd_replyf("spawn_prefab: out of memory\n");
        return;
    }

    tiled_object_t obj = {0};

    while (*p) {
        p = skip_ws(p);
        if (!*p) break;

        const char* key_start = p;
        while (*p && is_key_char(*p)) ++p;
        size_t klen = (size_t)(p - key_start);
        if (klen == 0 || *p != '(') {
            dbgcmd_replyf("spawn_prefab: expected key(value) at '%s'\n", key_start);
            free(path);
            free(obj.name);
            free_obj_props(&obj);
            return;
        }
        ++p; // consume '('
        const char* val_start = p;
        int depth = 1;
        while (*p && depth > 0) {
            if (*p == '(') ++depth;
            else if (*p == ')') {
                --depth;
                if (depth == 0) break;
            }
            ++p;
        }
        if (depth != 0) {
            dbgcmd_replyf("spawn_prefab: unmatched '(' in args\n");
            free(path);
            free(obj.name);
            free_obj_props(&obj);
            return;
        }
        size_t vlen = (size_t)(p - val_start);
        ++p; // consume ')'

        if (klen == 4 && memcmp(key_start, "name", 4) == 0) {
            free(obj.name);
            obj.name = dup_range(val_start, vlen);
            if (!obj.name) {
                dbgcmd_replyf("spawn_prefab: out of memory\n");
                free(path);
                free_obj_props(&obj);
                return;
            }
            continue;
        }

        if (klen == 3 && memcmp(key_start, "pos", 3) == 0) {
            char vbuf[64];
            size_t copy = vlen < sizeof(vbuf) - 1 ? vlen : sizeof(vbuf) - 1;
            memcpy(vbuf, val_start, copy);
            vbuf[copy] = '\0';
            float x = 0.0f, y = 0.0f;
            if (sscanf(vbuf, "%f , %f", &x, &y) != 2
                && sscanf(vbuf, "%f %f", &x, &y) != 2) {
                dbgcmd_replyf("spawn_prefab: bad pos value '%s' (want pos(x,y))\n", vbuf);
                free(path);
                free_obj_props(&obj);
                return;
            }
            obj.x = x;
            obj.y = y;
            obj.w = 0.0f;
            obj.h = 0.0f;
            continue;
        }

        if (!append_prop(&obj, key_start, klen, val_start, vlen)) {
            dbgcmd_replyf("spawn_prefab: out of memory adding property\n");
            free(path);
            free(obj.name);
            free_obj_props(&obj);
            return;
        }
    }

    ecs_entity_t e = pf_spawn_entity_from_path(path, &obj);
    ecs_entity_t null_e = ecs_null();
    if (e.idx == null_e.idx && e.gen == null_e.gen) {
        dbgcmd_replyf("spawn_prefab: failed to spawn '%s'\n", path);
    } else {
        dbgcmd_replyf("spawn_prefab: spawned '%s' at (%.1f, %.1f) entity=%u\n",
                      path, obj.x, obj.y, e.idx);
    }

    free(path);
    free(obj.name);
    free_obj_props(&obj);
}

void debug_command_register_spawn_prefab(void)
{
    dbgcmd_register_run("spawn_prefab", handle_run_spawn_prefab);
}

#endif
