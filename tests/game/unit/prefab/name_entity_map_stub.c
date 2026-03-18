#include "engine/services/name_entity_map/name_entity_map.h"

#include <stdbool.h>
#include <string.h>

typedef struct {
    char name[64];
    ecs_entity_t entity;
    bool used;
} name_slot_t;

static name_slot_t g_slots[16];

void test_name_map_reset(void)
{
    memset(g_slots, 0, sizeof(g_slots));
}

bool test_name_map_bind(const char* name, ecs_entity_t entity)
{
    if (!name || !name[0]) return false;
    for (int i = 0; i < 16; ++i) {
        if (!g_slots[i].used) {
            g_slots[i].used = true;
            strncpy(g_slots[i].name, name, sizeof(g_slots[i].name) - 1);
            g_slots[i].entity = entity;
            return true;
        }
    }
    return false;
}

void name_entity_map_init(void) { test_name_map_reset(); }
void name_entity_map_shutdown(void) { test_name_map_reset(); }

bool name_entity_map_get(const char* name, ecs_entity_t* out_entity)
{
    if (!name || !name[0]) return false;
    for (int i = 0; i < 16; ++i) {
        if (g_slots[i].used && strcmp(g_slots[i].name, name) == 0) {
            if (out_entity) *out_entity = g_slots[i].entity;
            return true;
        }
    }
    return false;
}

bool name_entity_map_unbind(const char* name, ecs_entity_t entity)
{
    if (!name || !name[0]) return false;
    for (int i = 0; i < 16; ++i) {
        if (g_slots[i].used &&
            strcmp(g_slots[i].name, name) == 0 &&
            g_slots[i].entity.idx == entity.idx &&
            g_slots[i].entity.gen == entity.gen) {
            g_slots[i].used = false;
            return true;
        }
    }
    return false;
}

bool name_entity_map_bind(const char* name, ecs_entity_t entity)
{
    return test_name_map_bind(name, entity);
}

void name_entity_map_on_add_component(int idx) { (void)idx; }
void name_entity_map_on_destroy_entity(int idx) { (void)idx; }
