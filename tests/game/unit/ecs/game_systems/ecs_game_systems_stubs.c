#include "ecs_game_systems_stubs.h"

#include "engine/ecs/core/ecs_core.h"
#include "engine/ecs/ecs_engine.h"
#include "engine/services/effects/fx_anim_library.h"
#include "game/game_manager.h"
#include "game/services/doors/door_registry.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

ComponentMask ecs_mask[ECS_MAX_ENTITIES];
uint32_t ecs_gen[ECS_MAX_ENTITIES];
uint32_t ecs_next_gen[ECS_MAX_ENTITIES];

cmp_position_t cmp_pos[ECS_MAX_ENTITIES];
cmp_velocity_t cmp_vel[ECS_MAX_ENTITIES];
cmp_anim_t cmp_anim[ECS_MAX_ENTITIES];
cmp_sprite_t cmp_spr[ECS_MAX_ENTITIES];
cmp_collider_t cmp_col[ECS_MAX_ENTITIES];
cmp_phys_body_t cmp_phys_body[ECS_MAX_ENTITIES];
cmp_trigger_t cmp_trigger[ECS_MAX_ENTITIES];
cmp_billboard_t cmp_billboard[ECS_MAX_ENTITIES];
cmp_name_t cmp_name[ECS_MAX_ENTITIES];

cmp_nav_intent_t cmp_nav_intent[ECS_MAX_ENTITIES];
cmp_nav_plan_t cmp_nav_plan[ECS_MAX_ENTITIES];
cmp_ai_facts_t cmp_ai_facts[ECS_MAX_ENTITIES];
cmp_ai_sight_t cmp_ai_sight[ECS_MAX_ENTITIES];
cmp_ai_hearing_t cmp_ai_hearing[ECS_MAX_ENTITIES];
cmp_ai_patrol_t cmp_ai_patrol[ECS_MAX_ENTITIES];
cmp_role_t cmp_role[ECS_MAX_ENTITIES];
cmp_security_node_t cmp_security_node[ECS_MAX_ENTITIES];
cmp_mech_action_t cmp_mech_action[ECS_MAX_ENTITIES];
cmp_ai_task_t cmp_ai_task[ECS_MAX_ENTITIES];
cmp_conveyor_t cmp_conveyor[ECS_MAX_ENTITIES];
cmp_conveyor_rider_t cmp_conveyor_rider[ECS_MAX_ENTITIES];
cmp_liftable_t cmp_liftable[ECS_MAX_ENTITIES];
cmp_grav_gun_t cmp_grav_gun[ECS_MAX_ENTITIES];
cmp_gun_charger_t cmp_gun_charger[ECS_MAX_ENTITIES];
cmp_empable_t cmp_empable[ECS_MAX_ENTITIES];
cmp_noise_maker_t cmp_noise_maker[ECS_MAX_ENTITIES];
cmp_door_t cmp_door[ECS_MAX_ENTITIES];
cmp_unloader_t cmp_unloader[ECS_MAX_ENTITIES];
cmp_unpacker_t cmp_unpacker[ECS_MAX_ENTITIES];
resource_type_t cmp_resource_type[ECS_MAX_ENTITIES];
item_type_t cmp_item_type[ECS_MAX_ENTITIES];
cmp_storage_t cmp_storage[ECS_MAX_ENTITIES];
cmp_recycle_bin_t cmp_recycle_bin[ECS_MAX_ENTITIES];
cmp_perception_inbox_t cmp_perception_inbox[ECS_MAX_ENTITIES];

ecs_component_t CMP_POS = 0;
ecs_component_t CMP_VEL = 1;
ecs_component_t CMP_ANIM = 2;
ecs_component_t CMP_SPR = 3;
ecs_component_t CMP_COL = 4;
ecs_component_t CMP_PHYS_BODY = 5;
ecs_component_t CMP_TRIGGER = 6;
ecs_component_t CMP_BILLBOARD = 7;
ecs_component_t CMP_NAME = 8;
ecs_component_t CMP_ROLE = 17;
ecs_component_t CMP_NAV_INTENT = 10;
ecs_component_t CMP_NAV_PLAN = 11;
ecs_component_t CMP_AI_TASK_LEGACY = 12;
ecs_component_t CMP_AI_FACTS = 13;
ecs_component_t CMP_AI_SIGHT = 14;
ecs_component_t CMP_AI_HEARING = 15;
ecs_component_t CMP_AI_PATROL = 16;
ecs_component_t CMP_AI_TASK = 18;
ecs_component_t CMP_SECURITY_NODE = 19;
ecs_component_t CMP_MECH_ACTION = 20;
ecs_component_t CMP_TARDAS = 21;
ecs_component_t CMP_RESOURCE = 22;
ecs_component_t CMP_ITEM = 37;
ecs_component_t CMP_STORAGE = 23;
ecs_component_t CMP_RECYCLE_BIN = 24;
ecs_component_t CMP_LIFTABLE = 25;
ecs_component_t CMP_CONVEYOR = 26;
ecs_component_t CMP_CONVEYOR_RIDER = 27;
ecs_component_t CMP_DOOR = 28;
ecs_component_t CMP_GRAV_GUN = 29;
ecs_component_t CMP_GUN_CHARGER = 30;
ecs_component_t CMP_EMPABLE = 31;
ecs_component_t CMP_NOISE_MAKER = 32;
ecs_component_t CMP_UNPACKER = 33;
ecs_component_t CMP_UNLOADER = 34;
ecs_component_t CMP_OPENS_DOOR = 35;
ecs_component_t CMP_PERCEPTION_INBOX = 36;

ecs_component_hook_fn phys_body_create_hook = NULL;

#define MAX_PROX_PAIRS 32
static ecs_prox_view_t g_prox_pairs[MAX_PROX_PAIRS];
static int g_prox_pair_count;
static ecs_prox_view_t g_prox_enter_pairs[MAX_PROX_PAIRS];
static int g_prox_enter_pair_count;
static ecs_prox_view_t g_prox_exit_pairs[MAX_PROX_PAIRS];
static int g_prox_exit_pair_count;

static bool g_storage_get_ok;
static int g_storage_get_counts[RESOURCE_TYPE_COUNT];
static int g_storage_get_capacity;
static bool g_storage_take_ok;
static resource_type_t g_storage_take_type;
static ecs_entity_t g_storage_find_player = { UINT32_MAX, 0 };
static int g_storage_add_calls;
static ecs_entity_t g_storage_add_last_entity;
static resource_type_t g_storage_add_last_type;
static int g_storage_add_last_count;
static int g_take_random_calls;
static ecs_entity_t g_take_random_last_entity;

static int g_destroy_calls;
static ecs_entity_t g_destroy_last_entity;
static int g_destroy_phys_body_calls;
static int g_destroy_phys_body_last_idx;

static char g_last_toast[128];

static ecs_entity_t g_spawn_result = { UINT32_MAX, 0 };
static char g_last_spawn_path[128];
static int g_cmp_add_position_calls;
static ecs_entity_t g_cmp_add_position_last_entity;
static float g_cmp_add_position_last_x;
static float g_cmp_add_position_last_y;

static const area_door_t *g_door_result;
static world_areas_point_kind_t g_room_kind = WORLD_AREAS_POINT_OUTSIDE;
static room_id_t g_room_id = ROOM_ID_INVALID;
static int g_visibility_current_room_calls;
static int g_visibility_last_current_room = -1;
static int g_visibility_doorway_calls;
static int g_visibility_last_room_a = -1;
static int g_visibility_last_room_b = -1;

static float g_move_axis_x;
static float g_move_axis_y;
static int g_player_tools_handle_input_calls;
static const input_t *g_player_tools_last_input;
static int g_freecam_on;

static ecs_entity_t g_find_player = { UINT32_MAX, 0 };
static int g_nav_goal_calls;
static ecs_entity_t g_nav_goal_last_entity;
static float g_nav_goal_last_x;
static float g_nav_goal_last_y;
static float g_nav_goal_last_speed;
static int g_game_over_calls;
static game_over_reason_t g_last_game_over_reason;

static bool g_world_has_map;
static const world_map_t *g_world_map;
static int g_world_set_tile_calls;
static int g_world_set_tile_last_layer;
static int g_world_set_tile_last_tx;
static int g_world_set_tile_last_ty;
static uint32_t g_world_set_tile_last_gid;

static ecs_entity_t g_door_connector_entity;
static int g_door_connector_id = -1;
static int g_door_update_calls;
static ecs_entity_t g_door_update_last_entity;
static int g_last_door_hearing_connector = -1;

void ecs_game_systems_stubs_reset(void)
{
    memset(ecs_mask, 0, sizeof(ecs_mask));
    memset(ecs_gen, 0, sizeof(ecs_gen));
    memset(ecs_next_gen, 0, sizeof(ecs_next_gen));
    memset(cmp_pos, 0, sizeof(cmp_pos));
    memset(cmp_vel, 0, sizeof(cmp_vel));
    memset(cmp_anim, 0, sizeof(cmp_anim));
    memset(cmp_spr, 0, sizeof(cmp_spr));
    memset(cmp_col, 0, sizeof(cmp_col));
    memset(cmp_phys_body, 0, sizeof(cmp_phys_body));
    memset(cmp_trigger, 0, sizeof(cmp_trigger));
    memset(cmp_billboard, 0, sizeof(cmp_billboard));
    memset(cmp_name, 0, sizeof(cmp_name));
    memset(cmp_nav_intent, 0, sizeof(cmp_nav_intent));
    memset(cmp_nav_plan, 0, sizeof(cmp_nav_plan));
    memset(cmp_ai_facts, 0, sizeof(cmp_ai_facts));
    memset(cmp_ai_sight, 0, sizeof(cmp_ai_sight));
    memset(cmp_ai_hearing, 0, sizeof(cmp_ai_hearing));
    memset(cmp_ai_patrol, 0, sizeof(cmp_ai_patrol));
    memset(cmp_role, 0, sizeof(cmp_role));
    memset(cmp_ai_task, 0, sizeof(cmp_ai_task));
    memset(cmp_security_node, 0, sizeof(cmp_security_node));
    memset(cmp_mech_action, 0, sizeof(cmp_mech_action));
    memset(cmp_conveyor, 0, sizeof(cmp_conveyor));
    memset(cmp_conveyor_rider, 0, sizeof(cmp_conveyor_rider));
    memset(cmp_liftable, 0, sizeof(cmp_liftable));
    memset(cmp_grav_gun, 0, sizeof(cmp_grav_gun));
    memset(cmp_gun_charger, 0, sizeof(cmp_gun_charger));
    memset(cmp_empable, 0, sizeof(cmp_empable));
    memset(cmp_noise_maker, 0, sizeof(cmp_noise_maker));
    memset(cmp_door, 0, sizeof(cmp_door));
    memset(cmp_unloader, 0, sizeof(cmp_unloader));
    memset(cmp_unpacker, 0, sizeof(cmp_unpacker));
    memset(cmp_resource_type, 0, sizeof(cmp_resource_type));
    memset(cmp_storage, 0, sizeof(cmp_storage));
    memset(cmp_recycle_bin, 0, sizeof(cmp_recycle_bin));
    memset(cmp_perception_inbox, 0, sizeof(cmp_perception_inbox));

    memset(g_prox_pairs, 0, sizeof(g_prox_pairs));
    g_prox_pair_count = 0;
    memset(g_prox_enter_pairs, 0, sizeof(g_prox_enter_pairs));
    g_prox_enter_pair_count = 0;
    memset(g_prox_exit_pairs, 0, sizeof(g_prox_exit_pairs));
    g_prox_exit_pair_count = 0;

    g_storage_get_ok = false;
    memset(g_storage_get_counts, 0, sizeof(g_storage_get_counts));
    g_storage_get_capacity = 0;
    g_storage_take_ok = false;
    g_storage_take_type = RESOURCE_TYPE_PLASTIC;
    g_storage_find_player = ecs_null();
    g_storage_add_calls = 0;
    g_storage_add_last_entity = ecs_null();
    g_storage_add_last_type = RESOURCE_TYPE_PLASTIC;
    g_storage_add_last_count = 0;
    g_take_random_calls = 0;
    g_take_random_last_entity = ecs_null();

    g_destroy_calls = 0;
    g_destroy_last_entity = ecs_null();
    g_destroy_phys_body_calls = 0;
    g_destroy_phys_body_last_idx = -1;

    g_last_toast[0] = '\0';

    g_spawn_result = ecs_null();
    g_last_spawn_path[0] = '\0';
    g_cmp_add_position_calls = 0;
    g_cmp_add_position_last_entity = ecs_null();
    g_cmp_add_position_last_x = 0.0f;
    g_cmp_add_position_last_y = 0.0f;

    g_door_result = NULL;
    g_room_kind = WORLD_AREAS_POINT_OUTSIDE;
    g_room_id = ROOM_ID_INVALID;
    g_visibility_current_room_calls = 0;
    g_visibility_last_current_room = -1;
    g_visibility_doorway_calls = 0;
    g_visibility_last_room_a = -1;
    g_visibility_last_room_b = -1;

    g_move_axis_x = 0.0f;
    g_move_axis_y = 0.0f;
    g_player_tools_handle_input_calls = 0;
    g_player_tools_last_input = NULL;
    g_freecam_on = 0;

    g_find_player = ecs_null();
    g_nav_goal_calls = 0;
    g_nav_goal_last_entity = ecs_null();
    g_nav_goal_last_x = 0.0f;
    g_nav_goal_last_y = 0.0f;
    g_nav_goal_last_speed = 0.0f;
    g_game_over_calls = 0;
    g_last_game_over_reason = REASON_MECH_SHOCK;

    g_world_has_map = false;
    g_world_map = NULL;
    g_world_set_tile_calls = 0;
    g_world_set_tile_last_layer = -1;
    g_world_set_tile_last_tx = -1;
    g_world_set_tile_last_ty = -1;
    g_world_set_tile_last_gid = 0u;

    g_door_connector_entity = ecs_null();
    g_door_connector_id = -1;
    g_door_update_calls = 0;
    g_door_update_last_entity = ecs_null();
    g_last_door_hearing_connector = -1;
}

void ecs_game_systems_stub_add_prox_pair(ecs_entity_t trigger_owner, ecs_entity_t matched_entity)
{
    if (g_prox_pair_count >= MAX_PROX_PAIRS) return;
    g_prox_pairs[g_prox_pair_count++] = (ecs_prox_view_t){
        .trigger_owner = trigger_owner,
        .matched_entity = matched_entity,
    };
}

void ecs_game_systems_stub_add_prox_enter_pair(ecs_entity_t trigger_owner, ecs_entity_t matched_entity)
{
    if (g_prox_enter_pair_count >= MAX_PROX_PAIRS) return;
    g_prox_enter_pairs[g_prox_enter_pair_count++] = (ecs_prox_view_t){
        .trigger_owner = trigger_owner,
        .matched_entity = matched_entity,
    };
}

void ecs_game_systems_stub_add_prox_exit_pair(ecs_entity_t trigger_owner, ecs_entity_t matched_entity)
{
    if (g_prox_exit_pair_count >= MAX_PROX_PAIRS) return;
    g_prox_exit_pairs[g_prox_exit_pair_count++] = (ecs_prox_view_t){
        .trigger_owner = trigger_owner,
        .matched_entity = matched_entity,
    };
}

void ecs_game_systems_stub_set_storage_get_result(bool ok,
                                                  const int counts[RESOURCE_TYPE_COUNT],
                                                  int capacity)
{
    g_storage_get_ok = ok;
    g_storage_get_capacity = capacity;
    if (counts) {
        memcpy(g_storage_get_counts, counts, sizeof(g_storage_get_counts));
    } else {
        memset(g_storage_get_counts, 0, sizeof(g_storage_get_counts));
    }
}

void ecs_game_systems_stub_set_storage_take_result(bool ok, resource_type_t type)
{
    g_storage_take_ok = ok;
    g_storage_take_type = type;
}

void ecs_game_systems_stub_set_storage_find_player(ecs_entity_t entity)
{
    g_storage_find_player = entity;
}

int ecs_game_systems_stub_storage_add_calls(void) { return g_storage_add_calls; }
ecs_entity_t ecs_game_systems_stub_storage_add_last_entity(void) { return g_storage_add_last_entity; }
resource_type_t ecs_game_systems_stub_storage_add_last_type(void) { return g_storage_add_last_type; }
int ecs_game_systems_stub_storage_add_last_count(void) { return g_storage_add_last_count; }

int ecs_game_systems_stub_take_random_calls(void) { return g_take_random_calls; }
ecs_entity_t ecs_game_systems_stub_take_random_last_entity(void) { return g_take_random_last_entity; }

int ecs_game_systems_stub_destroy_calls(void) { return g_destroy_calls; }
ecs_entity_t ecs_game_systems_stub_destroy_last_entity(void) { return g_destroy_last_entity; }
int ecs_game_systems_stub_destroy_phys_body_calls(void) { return g_destroy_phys_body_calls; }
int ecs_game_systems_stub_destroy_phys_body_last_idx(void) { return g_destroy_phys_body_last_idx; }

const char *ecs_game_systems_stub_last_toast(void) { return g_last_toast; }

void ecs_game_systems_stub_set_spawn_result(ecs_entity_t entity)
{
    g_spawn_result = entity;
}

const char *ecs_game_systems_stub_last_spawn_path(void) { return g_last_spawn_path; }
int ecs_game_systems_stub_cmp_add_position_calls(void) { return g_cmp_add_position_calls; }
ecs_entity_t ecs_game_systems_stub_cmp_add_position_last_entity(void) { return g_cmp_add_position_last_entity; }
float ecs_game_systems_stub_cmp_add_position_last_x(void) { return g_cmp_add_position_last_x; }
float ecs_game_systems_stub_cmp_add_position_last_y(void) { return g_cmp_add_position_last_y; }

void ecs_game_systems_stub_set_door_result(const area_door_t *door)
{
    g_door_result = door;
}

void ecs_game_systems_stub_set_room_result(world_areas_point_kind_t kind, room_id_t room_id)
{
    g_room_kind = kind;
    g_room_id = room_id;
}

int ecs_game_systems_stub_visibility_current_room_calls(void) { return g_visibility_current_room_calls; }
int ecs_game_systems_stub_visibility_last_current_room(void) { return g_visibility_last_current_room; }
int ecs_game_systems_stub_visibility_doorway_calls(void) { return g_visibility_doorway_calls; }
int ecs_game_systems_stub_visibility_last_room_a(void) { return g_visibility_last_room_a; }
int ecs_game_systems_stub_visibility_last_room_b(void) { return g_visibility_last_room_b; }

void ecs_game_systems_stub_set_move_axis(float x, float y)
{
    g_move_axis_x = x;
    g_move_axis_y = y;
}

int ecs_game_systems_stub_player_tools_handle_input_calls(void) { return g_player_tools_handle_input_calls; }
const input_t *ecs_game_systems_stub_player_tools_last_input(void) { return g_player_tools_last_input; }

void ecs_game_systems_stub_set_freecam(int on)
{
    g_freecam_on = on;
}

void ecs_game_systems_stub_set_find_player(ecs_entity_t entity)
{
    g_find_player = entity;
}

int ecs_game_systems_stub_nav_goal_calls(void) { return g_nav_goal_calls; }
ecs_entity_t ecs_game_systems_stub_nav_goal_last_entity(void) { return g_nav_goal_last_entity; }
float ecs_game_systems_stub_nav_goal_last_x(void) { return g_nav_goal_last_x; }
float ecs_game_systems_stub_nav_goal_last_y(void) { return g_nav_goal_last_y; }
float ecs_game_systems_stub_nav_goal_last_speed(void) { return g_nav_goal_last_speed; }
int ecs_game_systems_stub_game_over_calls(void) { return g_game_over_calls; }
game_over_reason_t ecs_game_systems_stub_last_game_over_reason(void) { return g_last_game_over_reason; }

void ecs_game_systems_stub_set_world_has_map(bool has_map)
{
    g_world_has_map = has_map;
}

void ecs_game_systems_stub_set_world_map(const world_map_t *map)
{
    g_world_map = map;
}

int ecs_game_systems_stub_world_set_tile_calls(void) { return g_world_set_tile_calls; }
int ecs_game_systems_stub_world_set_tile_last_layer(void) { return g_world_set_tile_last_layer; }
int ecs_game_systems_stub_world_set_tile_last_tx(void) { return g_world_set_tile_last_tx; }
int ecs_game_systems_stub_world_set_tile_last_ty(void) { return g_world_set_tile_last_ty; }
uint32_t ecs_game_systems_stub_world_set_tile_last_gid(void) { return g_world_set_tile_last_gid; }

void ecs_game_systems_stub_set_door_connector(ecs_entity_t entity, int connector_id)
{
    g_door_connector_entity = entity;
    g_door_connector_id = connector_id;
}

int ecs_game_systems_stub_door_update_calls(void) { return g_door_update_calls; }
ecs_entity_t ecs_game_systems_stub_door_update_last_entity(void) { return g_door_update_last_entity; }
int ecs_game_systems_stub_last_door_hearing_connector(void) { return g_last_door_hearing_connector; }

int ent_index_checked(ecs_entity_t e)
{
    if (e.gen == 0 || e.idx >= ECS_MAX_ENTITIES) return -1;
    if (ecs_gen[e.idx] != e.gen) return -1;
    return (int)e.idx;
}

int ent_index_unchecked(ecs_entity_t e)
{
    return (e.gen == 0 || e.idx >= ECS_MAX_ENTITIES) ? -1 : (int)e.idx;
}

bool ecs_alive_idx(int i)
{
    return i >= 0 && i < ECS_MAX_ENTITIES && ecs_gen[i] != 0;
}

bool ecs_alive_handle(ecs_entity_t e)
{
    int idx = ent_index_checked(e);
    return idx >= 0;
}

ecs_entity_t handle_from_index(int i)
{
    if (i < 0 || i >= ECS_MAX_ENTITIES || ecs_gen[i] == 0) return ecs_null();
    return (ecs_entity_t){ .idx = (uint32_t)i, .gen = ecs_gen[i] };
}

float clampf(float v, float a, float b)
{
    if (v < a) return a;
    if (v > b) return b;
    return v;
}

void ecs_register_component_destroy_hook(ecs_component_t comp, ecs_component_hook_fn fn)
{
    (void)comp;
    (void)fn;
}

void ecs_register_phys_body_create_hook(ecs_component_hook_fn fn)
{
    phys_body_create_hook = fn;
}

void ecs_destroy(ecs_entity_t e)
{
    int idx = ent_index_checked(e);
    ++g_destroy_calls;
    g_destroy_last_entity = e;
    if (idx >= 0) {
        ecs_mask[idx] = 0;
        ecs_gen[idx] = 0;
    }
}

void cmp_add_position(ecs_entity_t e, float x, float y)
{
    int idx = ent_index_checked(e);
    ++g_cmp_add_position_calls;
    g_cmp_add_position_last_entity = e;
    g_cmp_add_position_last_x = x;
    g_cmp_add_position_last_y = y;
    if (idx < 0) return;
    ecs_mask[idx] |= CMP_MASK(CMP_POS);
    cmp_pos[idx].x = x;
    cmp_pos[idx].y = y;
}

void ecs_phys_body_destroy_for_entity(int idx)
{
    ++g_destroy_phys_body_calls;
    g_destroy_phys_body_last_idx = idx;
}

ecs_prox_iter_t ecs_prox_stay_begin(void)
{
    ecs_prox_iter_t it = {0};
    return it;
}

bool ecs_prox_stay_next(ecs_prox_iter_t *it, ecs_prox_view_t *out)
{
    if (!it || !out || it->i >= g_prox_pair_count) return false;
    *out = g_prox_pairs[it->i++];
    return true;
}

ecs_prox_iter_t ecs_prox_enter_begin(void) { ecs_prox_iter_t it = {0}; return it; }
bool ecs_prox_enter_next(ecs_prox_iter_t *it, ecs_prox_view_t *out)
{
    if (!it || !out || it->i >= g_prox_enter_pair_count) return false;
    *out = g_prox_enter_pairs[it->i++];
    return true;
}
ecs_prox_iter_t ecs_prox_exit_begin(void) { ecs_prox_iter_t it = {0}; return it; }
bool ecs_prox_exit_next(ecs_prox_iter_t *it, ecs_prox_view_t *out)
{
    if (!it || !out || it->i >= g_prox_exit_pair_count) return false;
    *out = g_prox_exit_pairs[it->i++];
    return true;
}

bool ecs_storage_get(ecs_entity_t e, int out_counts[RESOURCE_TYPE_COUNT], int *out_capacity)
{
    (void)e;
    if (!g_storage_get_ok) return false;
    if (out_counts) memcpy(out_counts, g_storage_get_counts, sizeof(g_storage_get_counts));
    if (out_capacity) *out_capacity = g_storage_get_capacity;
    return true;
}

bool ecs_storage_add_resource(ecs_entity_t e, resource_type_t type, int count)
{
    ++g_storage_add_calls;
    g_storage_add_last_entity = e;
    g_storage_add_last_type = type;
    g_storage_add_last_count = count;
    return true;
}

bool ecs_storage_add_item(ecs_entity_t e, item_type_t type, int count)
{
    (void)e;
    (void)type;
    (void)count;
    return true;
}

bool ecs_storage_take_random_item(ecs_entity_t e, item_type_t *out_type)
{
    (void)e;
    if (out_type) *out_type = (item_type_t)0;
    return false;
}

int ecs_storage_item_total(ecs_entity_t e)
{
    (void)e;
    return 0;
}

bool ecs_storage_take_random(ecs_entity_t e, resource_type_t *out_type)
{
    ++g_take_random_calls;
    g_take_random_last_entity = e;
    if (!g_storage_take_ok) return false;
    if (out_type) *out_type = g_storage_take_type;
    return true;
}

ecs_entity_t ecs_storage_find_player(void)
{
    return g_storage_find_player;
}

ecs_entity_t ecs_storage_find_tardas(void)
{
    return ecs_null();
}

resource_type_t cmp_resource_type_from_index(int idx)
{
    if (idx < 0 || idx >= ECS_MAX_ENTITIES) return RESOURCE_TYPE_PLASTIC;
    return cmp_resource_type[idx];
}

bool cmp_resource_get_type(ecs_entity_t e, resource_type_t *out_type)
{
    int idx = ent_index_checked(e);
    if (idx < 0 || !out_type) return false;
    *out_type = cmp_resource_type[idx];
    return true;
}

const char *resource_type_to_string(resource_type_t type)
{
    switch (type) {
        case RESOURCE_TYPE_FERUS: return "Ferus";
        case RESOURCE_TYPE_NON_FERUS: return "NonFerus";
        case RESOURCE_TYPE_PLASTIC: return "Plastic";
        case RESOURCE_TYPE_GLASS: return "Glass";
        case RESOURCE_TYPE_BIO: return "Bio";
        default: return "Resource";
    }
}

void ui_toast(float secs, const char *fmt, ...)
{
    va_list args;
    (void)secs;
    va_start(args, fmt);
    vsnprintf(g_last_toast, sizeof(g_last_toast), fmt, args);
    va_end(args);
}

const area_door_t *world_areas_door_at_point(float wx, float wy)
{
    (void)wx;
    (void)wy;
    return g_door_result;
}

world_areas_point_kind_t world_areas_room_at_point(float wx, float wy, room_id_t *out_room)
{
    (void)wx;
    (void)wy;
    if (out_room) *out_room = g_room_id;
    return g_room_kind;
}

void visibility_set_current_room(int room_id)
{
    ++g_visibility_current_room_calls;
    g_visibility_last_current_room = room_id;
}

void visibility_set_in_doorway(int room_a, int room_b)
{
    ++g_visibility_doorway_calls;
    g_visibility_last_room_a = room_a;
    g_visibility_last_room_b = room_b;
}

ecs_entity_t pf_spawn_entity_from_path(const char *prefab_path, const tiled_object_t *obj)
{
    (void)obj;
    snprintf(g_last_spawn_path, sizeof(g_last_spawn_path), "%s", prefab_path ? prefab_path : "");
    return g_spawn_result;
}

void game_input_move_axis(const input_t *in, float *out_x, float *out_y)
{
    (void)in;
    if (out_x) *out_x = g_move_axis_x;
    if (out_y) *out_y = g_move_axis_y;
}

int freecam_get(void)
{
    return g_freecam_on;
}

void player_tools_handle_input(const input_t *in)
{
    ++g_player_tools_handle_input_calls;
    g_player_tools_last_input = in;
}

ecs_entity_t ecs_find_player(void)
{
    return g_find_player;
}

bool cmp_nav_intent_set_goal_world(ecs_entity_t e, float goal_x, float goal_y, float move_speed)
{
    ++g_nav_goal_calls;
    g_nav_goal_last_entity = e;
    g_nav_goal_last_x = goal_x;
    g_nav_goal_last_y = goal_y;
    g_nav_goal_last_speed = move_speed;
    return true;
}

void cmp_nav_intent_clear(ecs_entity_t e)
{
    int idx = ent_index_checked(e);
    if (idx < 0) return;
    if ((ecs_mask[idx] & CMP_MASK(CMP_NAV_INTENT)) == 0) return;
    cmp_nav_intent[idx].status = NAV_INTENT_NONE;
    cmp_nav_intent[idx].goal_x = cmp_pos[idx].x;
    cmp_nav_intent[idx].goal_y = cmp_pos[idx].y;
    cmp_nav_intent[idx].nav_room_id = -1;
    cmp_nav_intent[idx].nav_exit_room_id = -1;
}

void cmp_nav_plan_clear(ecs_entity_t e)
{
    int idx = ent_index_checked(e);
    if (idx < 0) return;
    cmp_nav_plan[idx] = (cmp_nav_plan_t){0};
    cmp_nav_plan[idx].goal_rule = NAV_GOAL_EXACT_POINT;
}

bool world_has_map(void)
{
    return g_world_has_map;
}

const world_map_t *world_get_map(void)
{
    return g_world_map;
}

bool world_set_tile_gid(int layer_idx, int tx, int ty, uint32_t raw_gid)
{
    ++g_world_set_tile_calls;
    g_world_set_tile_last_layer = layer_idx;
    g_world_set_tile_last_tx = tx;
    g_world_set_tile_last_ty = ty;
    g_world_set_tile_last_gid = raw_gid;
    return true;
}

int door_registry_find_connector_for_entity(ecs_entity_t e)
{
    if (e.idx == g_door_connector_entity.idx && e.gen == g_door_connector_entity.gen) {
        return g_door_connector_id;
    }
    return -1;
}

bool door_registry_get(int connector_id, door_plan_record_t* out)
{
    (void)connector_id;
    if (out) memset(out, 0, sizeof(*out));
    return false;
}

bool door_registry_connector_center(int connector_id, float* out_x, float* out_y)
{
    (void)connector_id;
    if (out_x) *out_x = 0.0f;
    if (out_y) *out_y = 0.0f;
    return false;
}

bool game_manager_should_block_input(void)
{
    return false;
}

void game_manager_game_over(game_over_reason_t reason)
{
    ++g_game_over_calls;
    g_last_game_over_reason = reason;
}

void door_registry_update_entity(ecs_entity_t e)
{
    ++g_door_update_calls;
    g_door_update_last_entity = e;
}

void ai_hearing_emit_door_event(int connector_id, ecs_entity_t source_entity)
{
    g_last_door_hearing_connector = connector_id;
    (void)source_entity;
}

bool fx_anim_library_spawn(const char* id, gfx_vec2 pos)
{
    (void)id;
    (void)pos;
    return true;
}
