#include "engine/runtime/entity_name_map_internal.h"

#include <string.h>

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

static void name_map_reset(void)
{
    for (int i = 0; i < NAME_MAP_CAPACITY; ++i) {
        g_name_map[i].name[0] = '\0';
        g_name_map[i].entity = ecs_null();
        g_name_map[i].state = NAME_SLOT_EMPTY;
    }
}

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
    strncpy(slot->name, name, sizeof(slot->name) - 1);
    slot->name[sizeof(slot->name) - 1] = '\0';
    slot->entity = ent;
    slot->state = NAME_SLOT_OCCUPIED;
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

void entity_name_map_init(void)
{
    name_map_reset();
}

void entity_name_map_shutdown(void)
{
    name_map_reset();
}

bool entity_name_map_get(const char* name, ecs_entity_t* out_entity)
{
    return name_map_lookup(name, out_entity);
}

void entity_name_map_on_add_component(int idx)
{
    if (idx < 0 || idx >= ECS_MAX_ENTITIES) return;
    if (!ecs_alive_idx(idx)) return;
    if (!(ecs_mask[idx] & CMP_NAME)) return;

    const char* name = cmp_name[idx].name;
    if (!name || name[0] == '\0') return;

    ecs_entity_t e = handle_from_index(idx);
    name_map_insert(name, e);
}

void entity_name_map_on_destroy_entity(int idx)
{
    if (idx < 0 || idx >= ECS_MAX_ENTITIES) return;

    const char* name = cmp_name[idx].name;
    if (!name || name[0] == '\0') return;

    ecs_entity_t e = handle_from_index(idx);
    name_map_remove(name, e);
}

