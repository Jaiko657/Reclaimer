#include "game/ecs/helpers/ecs_player_helpers.h"
#include "game/ecs/helpers/ecs_storage_helpers.h"
#include "game/debug/debug_commands/debug_command_player.h"
#include "engine/ecs/ecs.h"
#include "engine/ecs/ecs_core.h"
#include "engine/ecs/ecs_engine.h"
#include "engine/debug/debug_commands/debug_command_registry.h"

#if DEBUG_BUILD

#include <stdio.h>

static void handle_set_player_pos(const char* args)
{
    float x = 0.0f, y = 0.0f;
    if (sscanf(args, "%f %f", &x, &y) != 2) return;
    ecs_entity_t player = ecs_find_player();
    int idx = ent_index_checked(player);
    if (idx < 0) return;
    if (!(ecs_mask[idx] & CMP_POS)) return;
    cmp_pos[idx].x = x;
    cmp_pos[idx].y = y;
}

static void handle_get_player_pos(void)
{
    ecs_entity_t player = ecs_find_player();
    int idx = ent_index_checked(player);
    if (idx < 0 || !(ecs_mask[idx] & CMP_POS)) {
        printf("player_pos: none\n");
        return;
    }
    printf("player_pos: %.1f %.1f\n", cmp_pos[idx].x, cmp_pos[idx].y);
}

static bool find_player_with_storage(int* out_idx)
{
    ecs_entity_t player = ecs_storage_find_player();
    int idx = ent_index_checked(player);
    if (idx < 0 || (ecs_mask[idx] & CMP_STORAGE) == 0) {
        if (out_idx) *out_idx = -1;
        return false;
    }
    if (out_idx) *out_idx = idx;
    return true;
}

static void handle_set_player_storage_plastic(const char* args)
{
    int value = 0;
    if (sscanf(args, "%d", &value) != 1) return;
    if (value < 0) value = 0;

    int idx = -1;
    if (!find_player_with_storage(&idx) || idx < 0) return;
    cmp_storage[idx].counts[RESOURCE_TYPE_PLASTIC] = value;
}

static void handle_set_player_storage_metal(const char* args)
{
    int value = 0;
    if (sscanf(args, "%d", &value) != 1) return;
    if (value < 0) value = 0;

    int idx = -1;
    if (!find_player_with_storage(&idx) || idx < 0) return;
    cmp_storage[idx].counts[RESOURCE_TYPE_METAL] = value;
}

static void handle_get_player_storage_plastic(void)
{
    int idx = -1;
    if (!find_player_with_storage(&idx) || idx < 0) {
        printf("player_storage_plastic: none\n");
        return;
    }
    printf("player_storage_plastic: %d\n", cmp_storage[idx].counts[RESOURCE_TYPE_PLASTIC]);
}

static void handle_get_player_storage_metal(void)
{
    int idx = -1;
    if (!find_player_with_storage(&idx) || idx < 0) {
        printf("player_storage_metal: none\n");
        return;
    }
    printf("player_storage_metal: %d\n", cmp_storage[idx].counts[RESOURCE_TYPE_METAL]);
}

void debug_command_register_player(void)
{
    dbgcmd_register_set("player_pos", handle_set_player_pos);
    dbgcmd_register_get("player_pos", handle_get_player_pos);
    dbgcmd_register_set("player_storage_plastic", handle_set_player_storage_plastic);
    dbgcmd_register_get("player_storage_plastic", handle_get_player_storage_plastic);
    dbgcmd_register_set("player_storage_metal", handle_set_player_storage_metal);
    dbgcmd_register_get("player_storage_metal", handle_get_player_storage_metal);
}

#else

void player_debug_commands_register(void) {}

#endif

