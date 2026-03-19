#include "debug_str_stubs.h"

#include <string.h>
#include "engine/ecs/core/ecs_engine_components.h"
#include "engine/world/world_areas.h"
#include "game/ecs/ecs_game.h"
#include "game/ai/task_selection_debug.h"

cmp_position_t cmp_pos[ECS_MAX_ENTITIES];
cmp_velocity_t cmp_vel[ECS_MAX_ENTITIES];
cmp_sprite_t cmp_spr[ECS_MAX_ENTITIES];
cmp_collider_t cmp_col[ECS_MAX_ENTITIES];
cmp_trigger_t cmp_trigger[ECS_MAX_ENTITIES];
cmp_name_t cmp_name[ECS_MAX_ENTITIES];
cmp_player_t cmp_player[ECS_MAX_ENTITIES];
cmp_ai_facts_t cmp_ai_facts[ECS_MAX_ENTITIES];
cmp_ai_sight_t cmp_ai_sight[ECS_MAX_ENTITIES];
cmp_ai_hearing_t cmp_ai_hearing[ECS_MAX_ENTITIES];
cmp_ai_patrol_t cmp_ai_patrol[ECS_MAX_ENTITIES];
cmp_ai_task_t cmp_ai_task[ECS_MAX_ENTITIES];
cmp_perception_inbox_t cmp_perception_inbox[ECS_MAX_ENTITIES];
cmp_conveyor_t cmp_conveyor[ECS_MAX_ENTITIES];
cmp_conveyor_rider_t cmp_conveyor_rider[ECS_MAX_ENTITIES];
cmp_liftable_t cmp_liftable[ECS_MAX_ENTITIES];
cmp_grav_gun_t cmp_grav_gun[ECS_MAX_ENTITIES];
cmp_gun_charger_t cmp_gun_charger[ECS_MAX_ENTITIES];
cmp_door_t cmp_door[ECS_MAX_ENTITIES];
cmp_recycle_bin_t cmp_recycle_bin[ECS_MAX_ENTITIES];

ecs_component_t CMP_POS = 1;
ecs_component_t CMP_VEL = 2;
ecs_component_t CMP_SPR = 3;
ecs_component_t CMP_COL = 4;
ecs_component_t CMP_TRIGGER = 5;
ecs_component_t CMP_NAME = 6;
ecs_component_t CMP_PLAYER = 7;
ecs_component_t CMP_RECYCLE_BIN = 8;
ecs_component_t CMP_LIFTABLE = 9;
ecs_component_t CMP_CONVEYOR = 10;
ecs_component_t CMP_CONVEYOR_RIDER = 11;
ecs_component_t CMP_DOOR = 12;
ecs_component_t CMP_GRAV_GUN = 13;
ecs_component_t CMP_GUN_CHARGER = 14;
ecs_component_t CMP_AI_FACTS = 15;
ecs_component_t CMP_AI_SIGHT = 16;
ecs_component_t CMP_AI_HEARING = 17;
ecs_component_t CMP_AI_PATROL = 18;
ecs_component_t CMP_AI_TASK = 19;
ecs_component_t CMP_PERCEPTION_INBOX = 20;

static int g_forced_ent_index = -2;

void debug_str_stub_reset(void)
{
    memset(cmp_pos, 0, sizeof(cmp_pos));
    memset(cmp_vel, 0, sizeof(cmp_vel));
    memset(cmp_spr, 0, sizeof(cmp_spr));
    memset(cmp_col, 0, sizeof(cmp_col));
    memset(cmp_trigger, 0, sizeof(cmp_trigger));
    memset(cmp_name, 0, sizeof(cmp_name));
    memset(cmp_player, 0, sizeof(cmp_player));
    memset(cmp_ai_facts, 0, sizeof(cmp_ai_facts));
    memset(cmp_ai_sight, 0, sizeof(cmp_ai_sight));
    memset(cmp_ai_hearing, 0, sizeof(cmp_ai_hearing));
    memset(cmp_ai_patrol, 0, sizeof(cmp_ai_patrol));
    memset(cmp_ai_task, 0, sizeof(cmp_ai_task));
    memset(cmp_perception_inbox, 0, sizeof(cmp_perception_inbox));
    memset(cmp_conveyor, 0, sizeof(cmp_conveyor));
    memset(cmp_conveyor_rider, 0, sizeof(cmp_conveyor_rider));
    memset(cmp_liftable, 0, sizeof(cmp_liftable));
    memset(cmp_grav_gun, 0, sizeof(cmp_grav_gun));
    memset(cmp_gun_charger, 0, sizeof(cmp_gun_charger));
    memset(cmp_door, 0, sizeof(cmp_door));
    memset(cmp_recycle_bin, 0, sizeof(cmp_recycle_bin));
    g_forced_ent_index = -2;
}

void debug_str_stub_set_ent_index_result(int idx_or_minus_one)
{
    g_forced_ent_index = idx_or_minus_one;
}

int ent_index_checked(ecs_entity_t e)
{
    if (g_forced_ent_index != -2) {
        return g_forced_ent_index;
    }
    if (e.gen == 0) return -1;
    if (e.idx >= ECS_MAX_ENTITIES) return -1;
    return (int)e.idx;
}

const char* task_selection_task_name(ai_task_type_t task)
{
    switch (task) {
        case AI_TASK_NONE: return "NONE";
        case AI_TASK_PATROL: return "PATROL";
        case AI_TASK_DRONE_SPOT: return "DRONE_SPOT";
        case AI_TASK_DRONE_RADIO: return "DRONE_RADIO";
        case AI_TASK_DRONE_WAIT: return "DRONE_WAIT";
        case AI_TASK_DRONE_RETURN: return "DRONE_RETURN";
        default: return "UNKNOWN";
    }
}

bool location_point_strategic_valid(const location_point_t* p)
{
    if (!p) return false;
    if (p->area.room.type == LOCATION_AREA_TYPE_ROOM) {
        return p->area.room.room_id >= 0;
    }
    if (p->area.door.type == LOCATION_AREA_TYPE_DOOR) {
        return p->area.door.room_a >= 0 && p->area.door.room_b >= 0;
    }
    return false;
}

room_id_t location_area_room_for_graph(const location_area_t* a)
{
    if (!a) return ROOM_ID_INVALID;
    if (a->room.type == LOCATION_AREA_TYPE_ROOM) {
        return a->room.room_id;
    }
    if (a->door.type == LOCATION_AREA_TYPE_DOOR) {
        return a->door.room_a;
    }
    return ROOM_ID_INVALID;
}
