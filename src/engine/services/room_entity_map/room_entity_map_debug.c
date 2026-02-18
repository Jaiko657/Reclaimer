#include "room_entity_map.h"
#include "engine/world/world_areas.h"
#include "engine/debug/debug_commands/debug_command_registry.h"
#include <stdio.h>

static void handle_get_room_entity_map(const char* args)
{
    (void)args;
    const world_areas_t* areas = world_areas_get();
    if (!areas) {
        dbgcmd_replyf("room_entity_map: world_areas not loaded\n");
        return;
    }

    for (int ri = 0; ri < areas->room_count; ++ri) {
        int room_id = areas->rooms[ri].id;
        const room_entity_list_t* list = room_entity_map_get(room_id);
        if (!list) continue;

        dbgcmd_replyf("room %d: ", room_id);
        if (list->count == 0) {
            dbgcmd_replyf("(empty)\n");
        } else {
            for (int i = 0; i < list->count; ++i) {
                int e = list->entity_idx[i];
                if (i > 0) dbgcmd_replyf(", ");
                dbgcmd_replyf("%d", e);
            }
            dbgcmd_replyf("\n");
        }
    }
}

void debug_command_register_room_entity_map(void)
{
    dbgcmd_register_run("room_entity_map_log", handle_get_room_entity_map);
}