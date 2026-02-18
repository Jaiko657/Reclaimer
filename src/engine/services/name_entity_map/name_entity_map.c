#include "engine/services/name_entity_map/name_entity_map_internal.h"

#include <string.h>
#include <stdio.h>

typedef enum {
    NAME_SLOT_EMPTY = 0,
    NAME_SLOT_OCCUPIED,
    NAME_SLOT_TOMBSTONE
} name_slot_state_t;

typedef struct {
    char           name[64];
    ecs_entity_t   entity;
    name_slot_state_t state;
} name_slot_t;

// Load factor target: 0.5 at most typical; 2x ECS_MAX_ENTITIES slots.
#define NAME_MAP_CAPACITY (ECS_MAX_ENTITIES * 2)

static name_slot_t g_name_map[NAME_MAP_CAPACITY];

// Debug-only: track active names for easy printing
#if DEBUG_BUILD
#define DEBUG_NAME_LIST_CAPACITY 256
static char g_debug_names[DEBUG_NAME_LIST_CAPACITY][64];
static int g_debug_names_count = 0;
#endif

static void name_map_reset(void)
{
    for (int i = 0; i < NAME_MAP_CAPACITY; ++i) {
        g_name_map[i].name[0] = '\0';
        g_name_map[i].entity = ecs_null();
        g_name_map[i].state = NAME_SLOT_EMPTY;
    }
}

#if DEBUG_BUILD
static void debug_names_add(const char* name)
{
    if (!name || name[0] == '\0') return;
    // Check if already in list
    for (int i = 0; i < g_debug_names_count; ++i) {
        if (strcmp(g_debug_names[i], name) == 0) return;
    }
    // Add to list
    if (g_debug_names_count < DEBUG_NAME_LIST_CAPACITY) {
        strncpy(g_debug_names[g_debug_names_count], name, sizeof(g_debug_names[0]) - 1);
        g_debug_names[g_debug_names_count][sizeof(g_debug_names[0]) - 1] = '\0';
        g_debug_names_count++;
    }
}

static void debug_names_remove(const char* name)
{
    if (!name || name[0] == '\0') return;
    for (int i = 0; i < g_debug_names_count; ++i) {
        if (strcmp(g_debug_names[i], name) == 0) {
            // Shift remaining names
            for (int j = i; j < g_debug_names_count - 1; ++j) {
                strcpy(g_debug_names[j], g_debug_names[j + 1]);
            }
            g_debug_names_count--;
            return;
        }
    }
}

static void debug_names_reset(void)
{
    for (int i = 0; i < DEBUG_NAME_LIST_CAPACITY; ++i) {
        g_debug_names[i][0] = '\0';
    }
    g_debug_names_count = 0;
}
#endif

static uint32_t name_hash(const char* s)
{
    // FNV-1a 32-bit
    const uint32_t FNV_OFFSET = 2166136261u;
    const uint32_t FNV_PRIME  = 16777619u;
    uint32_t hash = FNV_OFFSET;
    for (const unsigned char* p = (const unsigned char*)s; *p; ++p) {
        hash ^= (uint32_t)(*p);
        hash *= FNV_PRIME;
    }
    return hash;
}

static int name_map_find_slot(const char* name, bool* out_found)
{
    uint32_t h = name_hash(name);
    int first_tombstone = -1;
    for (int probe = 0; probe < NAME_MAP_CAPACITY; ++probe) {
        int idx = (int)((h + (uint32_t)probe) % NAME_MAP_CAPACITY);
        name_slot_t* slot = &g_name_map[idx];
        if (slot->state == NAME_SLOT_EMPTY) {
            // Prefer first tombstone if we saw one.
            if (out_found) *out_found = false;
            return (first_tombstone >= 0) ? first_tombstone : idx;
        }
        if (slot->state == NAME_SLOT_TOMBSTONE) {
            if (first_tombstone < 0) first_tombstone = idx;
            continue;
        }
        if (slot->state == NAME_SLOT_OCCUPIED && strcmp(slot->name, name) == 0) {
            if (out_found) *out_found = true;
            return idx;
        }
    }
    if (out_found) *out_found = false;
    return (first_tombstone >= 0) ? first_tombstone : -1;
}

static bool name_map_insert(const char* name, ecs_entity_t ent)
{
    if (!name || name[0] == '\0') return false;
    bool found = false;
    int idx = name_map_find_slot(name, &found);
    if (idx < 0) return false;
    name_slot_t* slot = &g_name_map[idx];
    if (found && ecs_alive_handle(slot->entity) &&
        (slot->entity.idx != ent.idx || slot->entity.gen != ent.gen)) {
        return false;
    }
    strncpy(slot->name, name, sizeof(slot->name) - 1);
    slot->name[sizeof(slot->name) - 1] = '\0';
    slot->entity = ent;
    slot->state = NAME_SLOT_OCCUPIED;
#if DEBUG_BUILD
    debug_names_add(name);
#endif
    return true;
}

static bool name_map_remove(const char* name, ecs_entity_t ent)
{
    if (!name || name[0] == '\0') return false;
    bool found = false;
    int idx = name_map_find_slot(name, &found);
    if (!found || idx < 0) return false;
    name_slot_t* slot = &g_name_map[idx];
    // Only delete if the entity matches; prevents removing if name reused.
    if (!ecs_alive_handle(slot->entity) ||
        slot->entity.idx != ent.idx ||
        slot->entity.gen != ent.gen) {
        return false;
    }
    slot->name[0] = '\0';
    slot->entity = ecs_null();
    slot->state = NAME_SLOT_TOMBSTONE;
#if DEBUG_BUILD
    debug_names_remove(name);
#endif
    return true;
}

static bool name_map_lookup(const char* name, ecs_entity_t* out_entity)
{
    if (!name || name[0] == '\0') return false;
    bool found = false;
    int idx = name_map_find_slot(name, &found);
    if (!found || idx < 0) return false;
    name_slot_t* slot = &g_name_map[idx];
    if (!ecs_alive_handle(slot->entity)) {
        // Clean up stale entry.
        slot->name[0] = '\0';
        slot->entity = ecs_null();
        slot->state = NAME_SLOT_TOMBSTONE;
        return false;
    }
    if (out_entity) {
        *out_entity = slot->entity;
    }
    return true;
}

void name_entity_map_init(void)
{
    name_map_reset();
#if DEBUG_BUILD
    debug_names_reset();
#endif
}

void name_entity_map_shutdown(void)
{
    name_map_reset();
#if DEBUG_BUILD
    debug_names_reset();
#endif
}

bool name_entity_map_get(const char* name, ecs_entity_t* out_entity)
{
    return name_map_lookup(name, out_entity);
}

bool name_entity_map_unbind(const char* name, ecs_entity_t entity)
{
    return name_map_remove(name, entity);
}

bool name_entity_map_bind(const char* name, ecs_entity_t entity)
{
    if (!ecs_alive_handle(entity)) return false;
    return name_map_insert(name, entity);
}

void name_entity_map_on_add_component(int idx)
{
    if (idx < 0 || idx >= ECS_MAX_ENTITIES) return;
    if (!ecs_alive_idx(idx)) return;
    if (!(ecs_mask[idx] & CMP_MASK(CMP_NAME))) return;

    const char* name = cmp_name[idx].name;
    if (!name || name[0] == '\0') return;

    ecs_entity_t e = handle_from_index(idx);
    name_map_insert(name, e);
}

void name_entity_map_on_destroy_entity(int idx)
{
    if (idx < 0 || idx >= ECS_MAX_ENTITIES) return;

    const char* name = cmp_name[idx].name;
    if (!name || name[0] == '\0') return;

    ecs_entity_t e = handle_from_index(idx);
    name_map_remove(name, e);
}


#if DEBUG_BUILD
#include "engine/debug/debug_commands/debug_command_registry.h"
void name_entity_map_debug_print_all(void)
{
    if (g_debug_names_count == 0) {
        dbgcmd_replyf("name_entity_map: (empty)\n");
        return;
    }
    for (int i = 0; i < g_debug_names_count; ++i) {
        ecs_entity_t e = ecs_null();
        if (name_map_lookup(g_debug_names[i], &e)) {
            dbgcmd_replyf("  \"%s\" -> %u:%u\n", g_debug_names[i], e.idx, e.gen);
        }
    }
}

static void handle_get_name_entity_map(const char* args)
{
    (void)args;
    name_entity_map_debug_print_all();
}

void debug_command_register_name_entity_map(void)
{
    dbgcmd_register_run("name_entity_map_log", handle_get_name_entity_map);
}
#endif
