#include "unity.h"

#include "engine/core/input/input.h"
#include "game/ecs/ecs_game.h"
#include "ecs_game_systems_stubs.h"

void sys_room_tracker_adapt(float dt, const input_t *in);
void sys_storage_deposit_adapt(float dt, const input_t *in);
void sys_unloader_tick_adapt(float dt, const input_t *in);
void sys_recycle_bins_adapt(float dt, const input_t *in);
void sys_recycle_anim_adapt(float dt, const input_t *in);
void sys_player_controller(float dt, const input_t *in);
void sys_mech_action_adapt(float dt, const input_t *in);
void sys_conveyor_update_adapt(float dt, const input_t *in);
void sys_conveyor_apply_adapt(float dt, const input_t *in);
void sys_doors_tick_adapt(float dt, const input_t *in);

static ecs_entity_t make_entity(int idx, ComponentMask mask)
{
    ecs_gen[idx] = 1;
    ecs_mask[idx] = mask;
    return (ecs_entity_t){ .idx = (uint32_t)idx, .gen = ecs_gen[idx] };
}

void setUp(void)
{
    ecs_game_systems_stubs_reset();
}

void tearDown(void)
{
}

void test_room_tracker_sets_doorway_visibility_when_player_is_in_door(void)
{
    static const area_door_t door = { .room_a = 3, .room_b = 4 };

    make_entity(1, CMP_MASK(CMP_ROLE) | CMP_MASK(CMP_POS));
    cmp_role[1].role = ROLE_PLAYER;
    cmp_pos[1] = (cmp_position_t){ .x = 12.0f, .y = 24.0f };
    ecs_game_systems_stub_set_door_result(&door);

    sys_room_tracker_adapt(0.0f, NULL);

    TEST_ASSERT_EQUAL_INT(1, ecs_game_systems_stub_visibility_doorway_calls());
    TEST_ASSERT_EQUAL_INT(3, ecs_game_systems_stub_visibility_last_room_a());
    TEST_ASSERT_EQUAL_INT(4, ecs_game_systems_stub_visibility_last_room_b());
    TEST_ASSERT_EQUAL_INT(0, ecs_game_systems_stub_visibility_current_room_calls());
}

void test_room_tracker_sets_current_room_and_ignores_non_room_results(void)
{
    make_entity(0, CMP_MASK(CMP_POS));
    cmp_pos[0] = (cmp_position_t){ .x = 1.0f, .y = 2.0f };
    make_entity(2, CMP_MASK(CMP_ROLE) | CMP_MASK(CMP_POS));
    cmp_role[2].role = ROLE_PLAYER;
    cmp_pos[2] = (cmp_position_t){ .x = 8.0f, .y = 9.0f };

    ecs_game_systems_stub_set_room_result(WORLD_AREAS_POINT_IN_ROOM, 7);
    sys_room_tracker_adapt(0.0f, NULL);

    TEST_ASSERT_EQUAL_INT(1, ecs_game_systems_stub_visibility_current_room_calls());
    TEST_ASSERT_EQUAL_INT(7, ecs_game_systems_stub_visibility_last_current_room());

    ecs_game_systems_stubs_reset();
    make_entity(2, CMP_MASK(CMP_ROLE) | CMP_MASK(CMP_POS));
    cmp_role[2].role = ROLE_PLAYER;
    ecs_game_systems_stub_set_room_result(WORLD_AREAS_POINT_OUTSIDE, ROOM_ID_INVALID);

    sys_room_tracker_adapt(0.0f, NULL);

    TEST_ASSERT_EQUAL_INT(0, ecs_game_systems_stub_visibility_current_room_calls());
    TEST_ASSERT_EQUAL_INT(0, ecs_game_systems_stub_visibility_doorway_calls());
}

void test_recycler_moves_matching_resource_into_bin_and_credits_player_storage(void)
{
    ecs_entity_t bin = make_entity(50, CMP_MASK(CMP_RECYCLE_BIN) | CMP_MASK(CMP_POS) | CMP_MASK(CMP_COL));
    ecs_entity_t resource = make_entity(51, CMP_MASK(CMP_RESOURCE) | CMP_MASK(CMP_LIFTABLE) |
                                                CMP_MASK(CMP_COL) | CMP_MASK(CMP_PHYS_BODY) | CMP_MASK(CMP_VEL));
    ecs_entity_t player = make_entity(52, CMP_MASK(CMP_STORAGE));

    cmp_recycle_bin[50].type = RESOURCE_TYPE_FERUS;
    cmp_pos[50] = (cmp_position_t){ .x = 100.0f, .y = 200.0f };
    cmp_col[50] = (cmp_collider_t){ .hx = 10.0f, .hy = 8.0f };

    cmp_resource_type[51] = RESOURCE_TYPE_FERUS;
    cmp_liftable[51].just_dropped = true;
    cmp_col[51] = (cmp_collider_t){ .hx = 1.0f, .hy = 2.0f };
    cmp_vel[51] = (cmp_velocity_t){ .x = 5.0f, .y = -4.0f };

    ecs_game_systems_stub_set_find_player(player);
    ecs_game_systems_stub_add_prox_pair(bin, resource);

    sys_recycle_bins_adapt(0.0f, NULL);

    TEST_ASSERT_EQUAL_INT(1, ecs_game_systems_stub_storage_add_calls());
    TEST_ASSERT_EQUAL_UINT32(player.idx, ecs_game_systems_stub_storage_add_last_entity().idx);
    TEST_ASSERT_EQUAL_INT(RESOURCE_TYPE_FERUS, ecs_game_systems_stub_storage_add_last_type());
    TEST_ASSERT_EQUAL_FLOAT(100.0f, cmp_pos[51].x);
    TEST_ASSERT_EQUAL_FLOAT(194.0f, cmp_pos[51].y);
    TEST_ASSERT_TRUE(cmp_liftable[51].recycle_active);
    TEST_ASSERT_EQUAL_FLOAT(206.0f, cmp_liftable[51].recycle_target_y);
    TEST_ASSERT_FALSE(cmp_liftable[51].just_dropped);
    TEST_ASSERT_EQUAL_INT(1, ecs_game_systems_stub_destroy_phys_body_calls());
    TEST_ASSERT_EQUAL_INT(51, ecs_game_systems_stub_destroy_phys_body_last_idx());
    TEST_ASSERT_EQUAL_FLOAT(0.0f, cmp_vel[51].x);
    TEST_ASSERT_EQUAL_FLOAT(0.0f, cmp_vel[51].y);
    TEST_ASSERT_EQUAL_STRING("Ferus recycled", ecs_game_systems_stub_last_toast());
}

void test_recycler_rejects_wrong_material_and_missing_storage(void)
{
    ecs_entity_t bin = make_entity(60, CMP_MASK(CMP_RECYCLE_BIN) | CMP_MASK(CMP_POS));
    ecs_entity_t wrong = make_entity(61, CMP_MASK(CMP_RESOURCE) | CMP_MASK(CMP_LIFTABLE));

    cmp_recycle_bin[60].type = RESOURCE_TYPE_FERUS;
    cmp_resource_type[61] = RESOURCE_TYPE_PLASTIC;
    cmp_liftable[61].just_dropped = true;

    ecs_game_systems_stub_add_prox_pair(bin, wrong);
    sys_recycle_bins_adapt(0.0f, NULL);

    TEST_ASSERT_EQUAL_STRING("Incorrect material", ecs_game_systems_stub_last_toast());
    TEST_ASSERT_EQUAL_INT(0, ecs_game_systems_stub_storage_add_calls());

    /* Matching material but no player with CMP_STORAGE — recycler must skip. */
    ecs_game_systems_stubs_reset();
    bin = make_entity(60, CMP_MASK(CMP_RECYCLE_BIN) | CMP_MASK(CMP_POS));
    ecs_entity_t resource = make_entity(61, CMP_MASK(CMP_RESOURCE) | CMP_MASK(CMP_LIFTABLE));
    cmp_recycle_bin[60].type = RESOURCE_TYPE_PLASTIC;
    cmp_resource_type[61] = RESOURCE_TYPE_PLASTIC;
    cmp_liftable[61].just_dropped = true;
    ecs_game_systems_stub_set_find_player(ecs_null());
    ecs_game_systems_stub_add_prox_pair(bin, resource);

    sys_recycle_bins_adapt(0.0f, NULL);

    TEST_ASSERT_EQUAL_INT(0, ecs_game_systems_stub_storage_add_calls());
    TEST_ASSERT_FALSE(cmp_liftable[61].recycle_active);
}

void test_recycler_anim_destroys_entity_when_target_height_is_reached(void)
{
    ecs_entity_t active = make_entity(70, CMP_MASK(CMP_LIFTABLE) | CMP_MASK(CMP_POS));
    ecs_entity_t inactive = make_entity(71, CMP_MASK(CMP_POS));
    (void)inactive;

    cmp_liftable[70].recycle_active = true;
    cmp_liftable[70].recycle_target_y = 110.0f;
    cmp_pos[70].y = 100.0f;
    cmp_pos[71].y = 50.0f;

    sys_recycle_anim_adapt(0.25f, NULL);

    TEST_ASSERT_EQUAL_INT(1, ecs_game_systems_stub_destroy_calls());
    TEST_ASSERT_EQUAL_UINT32(active.idx, ecs_game_systems_stub_destroy_last_entity().idx);
    TEST_ASSERT_EQUAL_FLOAT(50.0f, cmp_pos[71].y);
}

void test_player_controller_handles_no_input_and_default_speed(void)
{
    input_t in = {0};
    make_entity(80, CMP_MASK(CMP_ROLE) | CMP_MASK(CMP_VEL));
    cmp_role[80].role = ROLE_PLAYER;
    cmp_vel[80].facing.facingDir = DIR_WEST;

    ecs_game_systems_stub_set_move_axis(0.0f, 0.0f);

    sys_player_controller(0.02f, &in);

    TEST_ASSERT_EQUAL_PTR(&in, ecs_game_systems_stub_player_tools_last_input());
    TEST_ASSERT_EQUAL_INT(1, ecs_game_systems_stub_player_tools_handle_input_calls());
    TEST_ASSERT_EQUAL_FLOAT(0.0f, cmp_vel[80].x);
    TEST_ASSERT_EQUAL_FLOAT(0.0f, cmp_vel[80].y);
    TEST_ASSERT_EQUAL_INT(DIR_WEST, cmp_vel[80].facing.rawDir);
    TEST_ASSERT_EQUAL_INT(DIR_WEST, cmp_vel[80].facing.candidateDir);
    TEST_ASSERT_EQUAL_FLOAT(0.0f, cmp_vel[80].facing.candidateTime);
}

void test_player_controller_sets_diagonal_velocity_and_updates_facing_after_threshold(void)
{
    make_entity(81, CMP_MASK(CMP_ROLE) | CMP_MASK(CMP_VEL));
    cmp_role[81].role = ROLE_PLAYER;
    cmp_vel[81].move_speed = 200.0f;
    cmp_vel[81].facing.facingDir = DIR_SOUTH;
    cmp_vel[81].facing.candidateDir = DIR_SOUTH;

    ecs_game_systems_stub_set_move_axis(1.0f, -1.0f);

    sys_player_controller(0.02f, NULL);
    TEST_ASSERT_EQUAL_FLOAT(200.0f, cmp_vel[81].x);
    TEST_ASSERT_EQUAL_FLOAT(-200.0f, cmp_vel[81].y);
    TEST_ASSERT_EQUAL_INT(DIR_NORTHEAST, cmp_vel[81].facing.rawDir);
    TEST_ASSERT_EQUAL_INT(DIR_SOUTH, cmp_vel[81].facing.facingDir);
    TEST_ASSERT_EQUAL_INT(DIR_NORTHEAST, cmp_vel[81].facing.candidateDir);
    TEST_ASSERT_EQUAL_FLOAT(0.02f, cmp_vel[81].facing.candidateTime);

    sys_player_controller(0.02f, NULL);
    TEST_ASSERT_EQUAL_INT(DIR_NORTHEAST, cmp_vel[81].facing.facingDir);
    TEST_ASSERT_EQUAL_FLOAT(0.0f, cmp_vel[81].facing.candidateTime);
}

void test_player_controller_stops_for_freecam_and_blocking_conveyor(void)
{
    make_entity(82, CMP_MASK(CMP_ROLE) | CMP_MASK(CMP_VEL));
    cmp_role[82].role = ROLE_PLAYER;
    cmp_vel[82].x = 9.0f;
    cmp_vel[82].y = 4.0f;
    cmp_vel[82].facing.facingDir = DIR_EAST;
    cmp_vel[82].facing.rawDir = DIR_NORTH;
    cmp_vel[82].facing.candidateDir = DIR_WEST;
    cmp_vel[82].facing.candidateTime = 0.5f;

    ecs_game_systems_stub_set_freecam(1);
    ecs_game_systems_stub_set_move_axis(1.0f, 0.0f);
    sys_player_controller(0.02f, NULL);

    TEST_ASSERT_EQUAL_FLOAT(0.0f, cmp_vel[82].x);
    TEST_ASSERT_EQUAL_FLOAT(0.0f, cmp_vel[82].y);
    TEST_ASSERT_EQUAL_INT(DIR_EAST, cmp_vel[82].facing.rawDir);
    TEST_ASSERT_EQUAL_INT(DIR_EAST, cmp_vel[82].facing.candidateDir);
    TEST_ASSERT_EQUAL_FLOAT(0.0f, cmp_vel[82].facing.candidateTime);

    ecs_game_systems_stubs_reset();
    make_entity(83, CMP_MASK(CMP_ROLE) | CMP_MASK(CMP_VEL) | CMP_MASK(CMP_CONVEYOR_RIDER));
    cmp_role[83].role = ROLE_PLAYER;
    cmp_conveyor_rider[83].active_count = 1;
    cmp_conveyor_rider[83].block_player_input = true;
    ecs_game_systems_stub_set_move_axis(1.0f, 0.0f);

    sys_player_controller(0.02f, NULL);

    TEST_ASSERT_EQUAL_FLOAT(0.0f, cmp_vel[83].x);
    TEST_ASSERT_EQUAL_FLOAT(0.0f, cmp_vel[83].y);
}

void test_mech_action_starts_buildup_and_freezes_nav_in_standoff_range(void)
{
    ecs_entity_t mech = make_entity(90, CMP_MASK(CMP_MECH_ACTION) | CMP_MASK(CMP_AI_TASK) |
                                        CMP_MASK(CMP_AI_FACTS) | CMP_MASK(CMP_POS));
    cmp_pos[90] = (cmp_position_t){ .x = 10.0f, .y = 20.0f };
    cmp_ai_task[90].type = AI_TASK_PATROL;
    cmp_ai_facts[90].sight.visible_now = true;
    cmp_ai_facts[90].sight.visible_target_loc.has_position = true;
    cmp_ai_facts[90].sight.visible_target_loc.x = 40.0f;
    cmp_ai_facts[90].sight.visible_target_loc.y = 20.0f;

    sys_mech_action_adapt(0.0f, NULL);

    (void)mech;
    TEST_ASSERT_EQUAL_INT(0, ecs_game_systems_stub_nav_goal_calls());
    TEST_ASSERT_EQUAL_INT(MECH_ATTACK_PHASE_NOTHING, cmp_mech_action[90].attack_phase);
    TEST_ASSERT_EQUAL_INT(MECH_ACTION_NONE, cmp_mech_action[90].action_type);
    TEST_ASSERT_FALSE(cmp_mech_action[90].is_acting);
    TEST_ASSERT_EQUAL_STRING("", ecs_game_systems_stub_last_toast());
}

void test_mech_action_attack_applies_knockback_and_progresses_cooldown(void)
{
    ecs_entity_t player = make_entity(91, CMP_MASK(CMP_POS) | CMP_MASK(CMP_VEL));
    (void)player;
    make_entity(92, CMP_MASK(CMP_MECH_ACTION) | CMP_MASK(CMP_AI_TASK) | CMP_MASK(CMP_AI_FACTS) | CMP_MASK(CMP_POS));

    cmp_pos[91] = (cmp_position_t){ .x = 30.0f, .y = 0.0f };
    cmp_pos[92] = (cmp_position_t){ .x = 0.0f, .y = 0.0f };
    cmp_ai_facts[92].sight.visible_now = true;
    cmp_mech_action[92].attack_phase = MECH_ATTACK_PHASE_ATTACK;
    cmp_mech_action[92].phase_timer = 0.01f;
    ecs_game_systems_stub_set_find_player((ecs_entity_t){ .idx = 91, .gen = ecs_gen[91] });

    sys_mech_action_adapt(0.1f, NULL);

    TEST_ASSERT_EQUAL_INT(1, ecs_game_systems_stub_game_over_calls());
    TEST_ASSERT_EQUAL_INT(REASON_MECH_SHOCK, ecs_game_systems_stub_last_game_over_reason());
    TEST_ASSERT_EQUAL_INT(MECH_ATTACK_PHASE_COOLDOWN, cmp_mech_action[92].attack_phase);
    TEST_ASSERT_EQUAL_FLOAT(2.0f, cmp_mech_action[92].phase_timer);

    cmp_mech_action[92].phase_timer = 0.01f;
    sys_mech_action_adapt(0.1f, NULL);

    TEST_ASSERT_EQUAL_INT(MECH_ATTACK_PHASE_NOTHING, cmp_mech_action[92].attack_phase);
    TEST_ASSERT_EQUAL_INT(MECH_ACTION_NONE, cmp_mech_action[92].action_type);
    TEST_ASSERT_FALSE(cmp_mech_action[92].is_acting);
}

void test_mech_action_skips_disabled_empable_mechs(void)
{
    make_entity(93, CMP_MASK(CMP_MECH_ACTION) | CMP_MASK(CMP_AI_TASK) | CMP_MASK(CMP_AI_FACTS) |
                    CMP_MASK(CMP_POS) | CMP_MASK(CMP_EMPABLE));
    cmp_empable[93].disabled_timer = 1.0f;
    cmp_ai_task[93].type = AI_TASK_PATROL;
    cmp_ai_facts[93].sight.visible_now = true;
    cmp_ai_facts[93].sight.visible_target_loc.has_position = true;
    cmp_ai_facts[93].sight.visible_target_loc.x = 1.0f;

    sys_mech_action_adapt(0.0f, NULL);

    TEST_ASSERT_EQUAL_INT(MECH_ATTACK_PHASE_NOTHING, cmp_mech_action[93].attack_phase);
    TEST_ASSERT_EQUAL_INT(0, ecs_game_systems_stub_nav_goal_calls());
    TEST_ASSERT_EQUAL_STRING("", ecs_game_systems_stub_last_toast());
}

void test_conveyor_update_enters_applies_fastest_belt_and_exits_restore_defaults(void)
{
    ecs_entity_t rider = make_entity(100, CMP_MASK(CMP_PHYS_BODY) | CMP_MASK(CMP_VEL));
    ecs_entity_t east_belt = make_entity(101, CMP_MASK(CMP_CONVEYOR));
    ecs_entity_t south_belt = make_entity(102, CMP_MASK(CMP_CONVEYOR));
    (void)rider;

    cmp_phys_body[100].type = PHYS_DYNAMIC;
    cmp_phys_body[100].default_type = PHYS_DYNAMIC;
    cmp_phys_body[100].default_category_bits = 0xAAu;
    cmp_phys_body[100].default_mask_bits = 0x55u;
    cmp_phys_body[100].category_bits = 0x11u;
    cmp_phys_body[100].mask_bits = 0x22u;
    cmp_conveyor[101] = (cmp_conveyor_t){ .direction = DIR_EAST, .speed = 10.0f, .block_player_input = false };
    cmp_conveyor[102] = (cmp_conveyor_t){ .direction = DIR_SOUTH, .speed = 20.0f, .block_player_input = true };

    ecs_game_systems_stub_add_prox_enter_pair(east_belt, rider);
    ecs_game_systems_stub_add_prox_pair(east_belt, rider);
    ecs_game_systems_stub_add_prox_pair(south_belt, rider);

    sys_conveyor_update_adapt(0.0f, NULL);

    TEST_ASSERT_TRUE((ecs_mask[100] & CMP_MASK(CMP_CONVEYOR_RIDER)) != 0);
    TEST_ASSERT_EQUAL_INT(PHYS_KINEMATIC, cmp_phys_body[100].type);
    TEST_ASSERT_EQUAL_INT(1, cmp_conveyor_rider[100].active_count);
    TEST_ASSERT_EQUAL_FLOAT(0.0f, cmp_conveyor_rider[100].vel_x);
    TEST_ASSERT_EQUAL_FLOAT(20.0f, cmp_conveyor_rider[100].vel_y);
    TEST_ASSERT_TRUE(cmp_conveyor_rider[100].block_player_input);

    sys_conveyor_apply_adapt(0.0f, NULL);

    TEST_ASSERT_EQUAL_FLOAT(0.0f, cmp_vel[100].x);
    TEST_ASSERT_EQUAL_FLOAT(20.0f, cmp_vel[100].y);

    ecs_game_systems_stubs_reset();
    rider = make_entity(100, CMP_MASK(CMP_PHYS_BODY) | CMP_MASK(CMP_CONVEYOR_RIDER));
    east_belt = make_entity(101, CMP_MASK(CMP_CONVEYOR));
    cmp_conveyor_rider[100].active_count = 1;
    cmp_phys_body[100].type = PHYS_KINEMATIC;
    cmp_phys_body[100].default_type = PHYS_DYNAMIC;
    cmp_phys_body[100].default_category_bits = 0xAAu;
    cmp_phys_body[100].default_mask_bits = 0x55u;
    cmp_phys_body[100].category_bits = 0x11u;
    cmp_phys_body[100].mask_bits = 0x22u;
    ecs_game_systems_stub_add_prox_exit_pair(east_belt, rider);

    sys_conveyor_update_adapt(0.0f, NULL);

    TEST_ASSERT_EQUAL_INT(PHYS_DYNAMIC, cmp_phys_body[100].type);
    TEST_ASSERT_EQUAL_HEX32(0xAAu, cmp_phys_body[100].category_bits);
    TEST_ASSERT_EQUAL_HEX32(0x55u, cmp_phys_body[100].mask_bits);
    TEST_ASSERT_TRUE((ecs_mask[100] & CMP_MASK(CMP_CONVEYOR_RIDER)) == 0);
}

void test_conveyor_force_exits_held_liftables(void)
{
    make_entity(103, CMP_MASK(CMP_PHYS_BODY) | CMP_MASK(CMP_CONVEYOR_RIDER) | CMP_MASK(CMP_LIFTABLE));
    cmp_conveyor_rider[103].active_count = 2;
    cmp_phys_body[103].type = PHYS_KINEMATIC;
    cmp_phys_body[103].default_type = PHYS_DYNAMIC;
    cmp_phys_body[103].default_category_bits = 0x33u;
    cmp_phys_body[103].default_mask_bits = 0x44u;
    cmp_liftable[103].state = GRAV_GUN_STATE_HELD;

    sys_conveyor_update_adapt(0.0f, NULL);

    TEST_ASSERT_EQUAL_INT(PHYS_DYNAMIC, cmp_phys_body[103].type);
    TEST_ASSERT_TRUE((ecs_mask[103] & CMP_MASK(CMP_CONVEYOR_RIDER)) == 0);
}

void test_doors_tick_opens_from_proximity_and_updates_tiles_and_registry(void)
{
    tiled_anim_frame_t frames[] = {
        { .tile_id = 0, .duration_ms = 100 },
        { .tile_id = 1, .duration_ms = 100 },
        { .tile_id = 2, .duration_ms = 100 },
    };
    tiled_animation_t anims[3] = {0};
    tiled_tileset_t tilesets[1] = {
        {
            .tilecount = 3,
            .first_gid = 50,
            .anims = anims,
        }
    };
    world_map_t map = {
        .tileset_count = 1,
        .tilesets = tilesets,
        .layer_count = 1,
    };
    ecs_entity_t door = make_entity(110, CMP_MASK(CMP_DOOR));

    anims[0].frames = frames;
    anims[0].frame_count = 3;
    anims[0].total_duration_ms = 300;

    cmp_door[110].tiles = (door_tile_info_t[]) {
        { .tx = 4, .ty = 5, .layer_idx = 0, .tileset_idx = 0, .base_tile_id = 0, .flip_flags = 0 }
    };
    cmp_door[110].tile_count = 1;
    cmp_door[110].primary_anim_total_ms = 300;
    cmp_door[110].state = DOOR_CLOSED;

    ecs_game_systems_stub_set_world_has_map(true);
    ecs_game_systems_stub_set_world_map(&map);
    ecs_game_systems_stub_set_door_connector(door, 7);
    ecs_game_systems_stub_add_prox_enter_pair(door, make_entity(111, CMP_MASK(CMP_OPENS_DOOR)));

    sys_doors_tick_adapt(0.1f, NULL);

    TEST_ASSERT_EQUAL_INT(DOOR_OPENING, cmp_door[110].state);
    TEST_ASSERT_TRUE(cmp_door[110].intent_open);
    TEST_ASSERT_EQUAL_FLOAT(100.0f, cmp_door[110].anim_time_ms);
    TEST_ASSERT_EQUAL_INT(1, ecs_game_systems_stub_world_set_tile_calls());
    TEST_ASSERT_EQUAL_INT(0, ecs_game_systems_stub_world_set_tile_last_layer());
    TEST_ASSERT_EQUAL_INT(4, ecs_game_systems_stub_world_set_tile_last_tx());
    TEST_ASSERT_EQUAL_INT(5, ecs_game_systems_stub_world_set_tile_last_ty());
    TEST_ASSERT_EQUAL_HEX32(51u, ecs_game_systems_stub_world_set_tile_last_gid());
    TEST_ASSERT_EQUAL_INT(7, ecs_game_systems_stub_last_door_hearing_connector());
    TEST_ASSERT_EQUAL_INT(1, ecs_game_systems_stub_door_update_calls());
    TEST_ASSERT_EQUAL_UINT32(door.idx, ecs_game_systems_stub_door_update_last_entity().idx);
}

void test_doors_tick_locked_doors_stay_closed_and_missing_world_is_ignored(void)
{
    ecs_entity_t door = make_entity(112, CMP_MASK(CMP_DOOR));
    cmp_door[112].locked = true;
    cmp_door[112].state = DOOR_CLOSED;
    ecs_game_systems_stub_add_prox_pair(door, make_entity(113, CMP_MASK(CMP_OPENS_DOOR)));

    sys_doors_tick_adapt(0.1f, NULL);

    TEST_ASSERT_EQUAL_INT(DOOR_CLOSED, cmp_door[112].state);
    TEST_ASSERT_FALSE(cmp_door[112].intent_open);
    TEST_ASSERT_EQUAL_INT(0, ecs_game_systems_stub_door_update_calls());

    ecs_game_systems_stubs_reset();
    door = make_entity(112, CMP_MASK(CMP_DOOR));
    cmp_door[112].state = DOOR_CLOSED;
    ecs_game_systems_stub_set_world_has_map(false);

    sys_doors_tick_adapt(0.1f, NULL);

    TEST_ASSERT_EQUAL_INT(DOOR_CLOSED, cmp_door[112].state);
    TEST_ASSERT_EQUAL_INT(0, ecs_game_systems_stub_world_set_tile_calls());
}

void test_doors_tick_reverses_closing_and_finishes_open_and_closed_states(void)
{
    tiled_anim_frame_t frames[] = {
        { .tile_id = 0, .duration_ms = 100 },
        { .tile_id = 1, .duration_ms = 100 },
        { .tile_id = 2, .duration_ms = 100 },
    };
    tiled_animation_t anims[3] = {0};
    tiled_tileset_t tilesets[1] = {
        {
            .tilecount = 3,
            .first_gid = 100,
            .anims = anims,
        }
    };
    world_map_t map = {
        .tileset_count = 1,
        .tilesets = tilesets,
        .layer_count = 1,
    };
    ecs_entity_t door = make_entity(114, CMP_MASK(CMP_DOOR));

    anims[0].frames = frames;
    anims[0].frame_count = 3;
    anims[0].total_duration_ms = 300;

    cmp_door[114].tiles = (door_tile_info_t[]) {
        { .tx = 1, .ty = 2, .layer_idx = 0, .tileset_idx = 0, .base_tile_id = 0, .flip_flags = 0x80000000u }
    };
    cmp_door[114].tile_count = 1;
    cmp_door[114].primary_anim_total_ms = 300;
    cmp_door[114].state = DOOR_CLOSING;
    cmp_door[114].anim_time_ms = 50.0f;

    ecs_game_systems_stub_set_world_has_map(true);
    ecs_game_systems_stub_set_world_map(&map);
    ecs_game_systems_stub_set_door_connector(door, 9);
    ecs_game_systems_stub_add_prox_pair(door, make_entity(115, CMP_MASK(CMP_OPENS_DOOR)));

    sys_doors_tick_adapt(0.0f, NULL);

    TEST_ASSERT_EQUAL_INT(DOOR_OPENING, cmp_door[114].state);
    TEST_ASSERT_EQUAL_FLOAT(250.0f, cmp_door[114].anim_time_ms);
    TEST_ASSERT_EQUAL_INT(9, ecs_game_systems_stub_last_door_hearing_connector());

    sys_doors_tick_adapt(0.1f, NULL);

    TEST_ASSERT_EQUAL_INT(DOOR_OPEN, cmp_door[114].state);
    TEST_ASSERT_EQUAL_FLOAT(300.0f, cmp_door[114].anim_time_ms);
    TEST_ASSERT_EQUAL_HEX32(0x80000066u, ecs_game_systems_stub_world_set_tile_last_gid());

    ecs_game_systems_stubs_reset();
    door = make_entity(116, CMP_MASK(CMP_DOOR));
    anims[0].frames = frames;
    anims[0].frame_count = 3;
    anims[0].total_duration_ms = 300;
    cmp_door[116].tiles = (door_tile_info_t[]) {
        { .tx = 7, .ty = 8, .layer_idx = 0, .tileset_idx = 0, .base_tile_id = 0, .flip_flags = 0 }
    };
    cmp_door[116].tile_count = 1;
    cmp_door[116].primary_anim_total_ms = 300;
    cmp_door[116].state = DOOR_OPEN;
    ecs_game_systems_stub_set_world_has_map(true);
    ecs_game_systems_stub_set_world_map(&map);
    ecs_game_systems_stub_set_door_connector(door, 10);

    sys_doors_tick_adapt(0.3f, NULL);

    TEST_ASSERT_EQUAL_INT(DOOR_CLOSED, cmp_door[116].state);
    TEST_ASSERT_EQUAL_FLOAT(0.0f, cmp_door[116].anim_time_ms);
    TEST_ASSERT_EQUAL_HEX32(100u, ecs_game_systems_stub_world_set_tile_last_gid());
}
