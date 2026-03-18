#include "game/debug/door_lock_tool/door_lock_tool.h"

#if DEBUG_BUILD

#include "engine/debug/debug_commands/debug_command_registry.h"
#include "engine/ecs/core/ecs_core.h"
#include "engine/services/toast/toast.h"
#include "engine/world/world_areas.h"
#include "game/services/doors/door_registry.h"
#include "game/ecs/ecs_game.h"

#include <stdio.h>

static bool s_enabled = false;

void door_lock_toggle_tool_set_enabled(bool v)
{
    s_enabled = v;
}

bool door_lock_toggle_tool_get_enabled(void)
{
    return s_enabled;
}

static int find_door_id(const world_areas_t* areas, const area_door_t* door)
{
    if (!areas || !door) return -1;
    for (int i = 0; i < areas->door_count; ++i) {
        if (&areas->doors[i] == door) {
            return i;
        }
    }
    return -1;
}

static bool get_door_entity_idx(int door_id, int* out_idx)
{
    if (!out_idx) return false;
    door_plan_record_t record;
    if (!door_registry_get(door_id, &record)) return false;
    if (!ecs_alive_handle(record.door_entity)) return false;
    int idx = ent_index_checked(record.door_entity);
    if (idx < 0) return false;
    if ((ecs_mask[idx] & CMP_MASK(CMP_DOOR)) == 0) return false;
    *out_idx = idx;
    return true;
}

static void show_click_toast(int door_id, bool locked)
{
    char label[64];
    door_registry_format_connector(door_id, label, sizeof(label));
    ui_toast(1.5f, "%s %s", label, locked ? "locked" : "unlocked");
}

void door_lock_toggle_tool_on_click(float world_x, float world_y)
{
    if (!door_registry_ready()) {
        ui_toast(1.5f, "Door lock tool: registry not ready");
        return;
    }

    const area_door_t* door = world_areas_door_at_point(world_x, world_y);
    if (!door) {
        ui_toast(1.5f, "Door lock tool: no door here");
        return;
    }

    const world_areas_t* areas = world_areas_get();
    if (!areas) {
        ui_toast(1.5f, "Door lock tool: no area data");
        return;
    }
    int door_id = find_door_id(areas, door);
    if (door_id < 0) {
        ui_toast(1.5f, "Door lock tool: unknown door");
        return;
    }

    int idx = -1;
    if (!get_door_entity_idx(door_id, &idx)) {
        ui_toast(1.5f, "Door lock tool: entity missing");
        return;
    }

    bool next_locked = !cmp_door[idx].locked;
    cmp_door[idx].locked = next_locked;
    door_registry_update_entity(handle_from_index(idx));
    show_click_toast(door_id, next_locked);
}

static void handle_set_door_lock_toggle_tool(const char* args)
{
    int v = 0;
    if (sscanf(args, "%d", &v) != 1 || (v != 0 && v != 1)) {
        dbgcmd_replyf("usage: set door_lock_toggle_tool <0|1>\n");
        return;
    }
    door_lock_toggle_tool_set_enabled(v != 0);
    ui_toast(1.0f, "Door lock toggle tool: %s",
             door_lock_toggle_tool_get_enabled() ? "on" : "off");
}

static void handle_get_door_lock_toggle_tool(const char* args)
{
    (void)args;
    dbgcmd_replyf("door_lock_toggle_tool: %s\n",
           door_lock_toggle_tool_get_enabled() ? "true" : "false");
}

static void handle_run_door_lock_toggle_tool_toggle(const char* args)
{
    (void)args;
    door_lock_toggle_tool_set_enabled(!door_lock_toggle_tool_get_enabled());
    ui_toast(1.0f, "Door lock toggle tool: %s",
             door_lock_toggle_tool_get_enabled() ? "on" : "off");
}

void debug_command_register_door_lock_toggle_tool(void)
{
    dbgcmd_register_set("door_lock_toggle_tool", handle_set_door_lock_toggle_tool);
    dbgcmd_register_get("door_lock_toggle_tool", handle_get_door_lock_toggle_tool);
    dbgcmd_register_run("door_lock_toggle_tool_toggle", handle_run_door_lock_toggle_tool_toggle);
}

#endif
