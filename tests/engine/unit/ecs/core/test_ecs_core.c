#include "unity.h"

#include "engine/core/gfx/gfx_types.h"
#include "engine/ecs/ecs.h"
#include "engine/ecs/ecs_billboards.h"
#include "game/ecs/ecs_game.h"
#include "engine/ecs/ecs_render.h"
#include "ecs_core_stubs.h"
#include "engine/core/input/input.h"
#include "engine/app/engine_scheduler/engine_register_systems.h"
#include "game/ecs/schedule_systems_game_register_all.h"
#include "game/services/navigation/location_point.h"
#include "engine/tiled/tiled_types.h"

void ecs_component_noise_maker_register(void);
void ecs_component_ai_role_register(void);
void ecs_component_ai_task_register(void);
void ecs_component_doors_register(void);
void ecs_component_nav_intent_register(void);
void ecs_component_nav_plan_register(void);
void ecs_register_name_component_hooks(void);
void sys_prox_build_adapt(float dt, const input_t* in);
void sys_billboards_adapt(float dt, const input_t* in);
void sys_effects_tick_begin_adapt(float dt, const input_t* in);

static bool billboard_filter_reject_all(int trigger_idx, int matched_idx, void* data)
{
    (void)trigger_idx;
    (void)matched_idx;
    (void)data;
    return false;
}

void setUp(void)
{
    ecs_core_stub_reset();
    ecs_init();
    ecs_component_ai_role_register();
    ecs_component_ai_task_register();
    ecs_component_doors_register();
    ecs_component_noise_maker_register();
    ecs_component_nav_intent_register();
    ecs_component_nav_plan_register();
    ecs_engine_init();
    engine_register_systems();
    schedule_systems_game_register_all();
}

void tearDown(void)
{
    ecs_engine_shutdown();
    ecs_shutdown();
}

void test_ecs_create_destroy_reuses_slot_and_gen(void)
{
    ecs_entity_t e1 = ecs_create();
    TEST_ASSERT_TRUE(ecs_alive_handle(e1));
    TEST_ASSERT_EQUAL_UINT32(0u, e1.idx);
    TEST_ASSERT_EQUAL_UINT32(1u, e1.gen);

    ecs_destroy(e1);
    TEST_ASSERT_FALSE(ecs_alive_handle(e1));

    ecs_entity_t e2 = ecs_create();
    TEST_ASSERT_EQUAL_UINT32(e1.idx, e2.idx);
    TEST_ASSERT_TRUE(e2.gen != e1.gen);
}

void test_ecs_init_registers_systems_and_tick_runs_phases(void)
{
#if DEBUG_BUILD
    const int expected_registers = 33;
#else
    const int expected_registers = 32;
#endif
    TEST_ASSERT_EQUAL_INT(expected_registers, g_ecs_register_system_calls);

    input_t in = {0};
    engine_scheduler_tick(0.016f, &in);

    TEST_ASSERT_EQUAL_INT(1, g_ecs_phase_calls[PHASE_INPUT]);
    TEST_ASSERT_EQUAL_INT(1, g_ecs_phase_calls[PHASE_SIM_PRE]);
    TEST_ASSERT_EQUAL_INT(1, g_ecs_phase_calls[PHASE_PHYSICS]);
    TEST_ASSERT_EQUAL_INT(1, g_ecs_phase_calls[PHASE_SIM_POST]);
    TEST_ASSERT_EQUAL_INT(1, g_ecs_phase_calls[PHASE_DEBUG]);

    TEST_ASSERT_EQUAL_INT(5, g_ecs_phase_order_count);
    TEST_ASSERT_EQUAL_INT(PHASE_INPUT, g_ecs_phase_order[0]);
    TEST_ASSERT_EQUAL_INT(PHASE_SIM_PRE, g_ecs_phase_order[1]);
    TEST_ASSERT_EQUAL_INT(PHASE_PHYSICS, g_ecs_phase_order[2]);
    TEST_ASSERT_EQUAL_INT(PHASE_SIM_POST, g_ecs_phase_order[3]);
    TEST_ASSERT_EQUAL_INT(PHASE_DEBUG, g_ecs_phase_order[4]);

    engine_scheduler_present(0.1f);
    TEST_ASSERT_EQUAL_INT(1, g_ecs_phase_calls[PHASE_PRE_RENDER]);
    TEST_ASSERT_EQUAL_INT(1, g_ecs_phase_calls[PHASE_RENDER]);
}

void test_ecs_get_position_on_entity(void)
{
    ecs_entity_t ent = ecs_create();
    gfx_vec2 pos = {0};
    TEST_ASSERT_FALSE(ecs_get_position(ent, &pos));

    cmp_add_position(ent, 3.0f, 4.0f);
    TEST_ASSERT_TRUE(ecs_get_position(ent, &pos));
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 3.0f, pos.x);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 4.0f, pos.y);

    ecs_entity_t other = ecs_create();
    TEST_ASSERT_FALSE(ecs_get_position(other, &pos));
}

void test_cmp_add_billboard_warns_without_trigger(void)
{
    ecs_entity_t e = ecs_create();
    cmp_add_billboard(e, "Hello", 1.0f, 2.0f, BILLBOARD_ACTIVE);

    int idx = ent_index_checked(e);
    TEST_ASSERT_TRUE(idx >= 0);
    TEST_ASSERT_TRUE(ecs_mask[idx] & CMP_MASK(CMP_BILLBOARD));
    TEST_ASSERT_EQUAL_INT(1, g_log_warn_calls);
}

void test_cmp_add_liftable_initializes_empty(void)
{
    ecs_entity_t e = ecs_create();
    cmp_add_liftable(e);

    int idx = ent_index_checked(e);
    TEST_ASSERT_TRUE(idx >= 0);
    TEST_ASSERT_EQUAL_INT(GRAV_GUN_STATE_FREE, cmp_liftable[idx].state);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.0f, cmp_liftable[idx].pickup_distance);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.0f, cmp_liftable[idx].pickup_radius);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.0f, cmp_liftable[idx].max_hold_distance);
}

void test_cmp_add_grav_gun_initializes_charge(void)
{
    ecs_entity_t e = ecs_create();
    cmp_add_grav_gun(e);

    int idx = ent_index_checked(e);
    TEST_ASSERT_TRUE(idx >= 0);
    TEST_ASSERT_FALSE(cmp_grav_gun[idx].held);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 1.0f, cmp_grav_gun[idx].charge);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 1.0f, cmp_grav_gun[idx].max_charge);
    TEST_ASSERT_TRUE(cmp_grav_gun[idx].drain_rate > 0.0f);
    TEST_ASSERT_TRUE(cmp_grav_gun[idx].regen_rate > 0.0f);
}

void test_ecs_destroy_releases_resources(void)
{
    int remove_calls_before = g_door_registry_remove_calls;
    ecs_entity_t e = ecs_create();
    cmp_add_position(e, 1.0f, 2.0f);
    cmp_add_size(e, 3.0f, 4.0f);
    cmp_add_phys_body(e, PHYS_DYNAMIC, 2.0f, 1u, 0xFFFFFFFFu);
    cmp_add_sprite_handle(e, (tex_handle_t){2, 3}, gfx_rect_xywh(0.0f, 0.0f, 1.0f, 1.0f), 0.0f, 0.0f, 0.0f);
    door_tile_xy_t tiles[1] = { {1, 1} };
    cmp_add_door(e, 5.0f, 1, tiles);

    ecs_destroy(e);

    TEST_ASSERT_EQUAL_INT(0, g_phys_destroy_calls);
    TEST_ASSERT_EQUAL_INT(0, g_asset_release_calls);
    TEST_ASSERT_EQUAL_INT(remove_calls_before + 1, g_door_registry_remove_calls);
}

void test_ecs_mark_cleanup_and_destroy_pipeline(void)
{
    ecs_entity_t e = ecs_create();
    cmp_add_position(e, 1.0f, 2.0f);
    cmp_add_sprite_handle(e, (tex_handle_t){2, 3}, gfx_rect_xywh(0.0f, 0.0f, 1.0f, 1.0f), 0.0f, 0.0f, 0.0f);

    ecs_mark_destroy(e);
    ecs_cleanup_marked();

    TEST_ASSERT_EQUAL_INT(0, g_asset_release_calls);
    TEST_ASSERT_TRUE(ecs_alive_handle(e));

    ecs_destroy_marked();

    TEST_ASSERT_EQUAL_UINT32(0u, ecs_gen[e.idx]);
    TEST_ASSERT_EQUAL_INT(0, g_asset_release_calls);
}

void test_cmp_add_phys_body_creates_when_requirements_met(void)
{
    ecs_entity_t e = ecs_create();
    cmp_add_position(e, 1.0f, 2.0f);
    cmp_add_size(e, 3.0f, 4.0f);
    cmp_add_phys_body(e, PHYS_DYNAMIC, 2.0f, 1u, 0xFFFFFFFFu);

    int idx = ent_index_checked(e);
    TEST_ASSERT_TRUE(idx >= 0);
    TEST_ASSERT_TRUE((ecs_mask[idx] & (CMP_MASK(CMP_POS) | CMP_MASK(CMP_COL) | CMP_MASK(CMP_PHYS_BODY))) == (CMP_MASK(CMP_POS) | CMP_MASK(CMP_COL) | CMP_MASK(CMP_PHYS_BODY)));
    TEST_ASSERT_FALSE(cmp_phys_body[idx].created);
    TEST_ASSERT_EQUAL_INT(0, g_phys_create_calls);
}

void test_cmp_add_sprite_path_addrefs_and_releases(void)
{
    ecs_entity_t e = ecs_create();
    cmp_add_sprite_path(e, "dummy.png", gfx_rect_xywh(0.0f, 0.0f, 1.0f, 1.0f), 0.5f, 0.5f, 0.0f);

    TEST_ASSERT_EQUAL_INT(1, g_asset_acquire_calls);
    TEST_ASSERT_EQUAL_INT(1, g_asset_addref_calls);
    TEST_ASSERT_EQUAL_INT(1, g_asset_release_calls);
}

void test_cmp_add_door_registers_and_unregisters(void)
{
    ecs_entity_t e = ecs_create();
    door_tile_xy_t tiles[2] = { {1,2}, {3,4} };
    int add_calls_before = g_door_registry_add_calls;
    cmp_add_door(e, 10.0f, 2, tiles);

    TEST_ASSERT_EQUAL_INT(add_calls_before + 1, g_door_registry_add_calls);

    cmp_add_door(e, 5.0f, 0, NULL);
    TEST_ASSERT_EQUAL_INT(add_calls_before + 2, g_door_registry_add_calls);

    ecs_destroy(e);
    TEST_ASSERT_EQUAL_INT(1, g_door_registry_remove_calls);
}

void test_helpers_validate_handles_and_clampf(void)
{
    ecs_entity_t e = ecs_create();
    TEST_ASSERT_TRUE(ecs_alive_idx((int)e.idx));
    TEST_ASSERT_EQUAL_INT((int)e.idx, ent_index_checked(e));

    ecs_entity_t wrong_gen = { e.idx, e.gen + 1 };
    TEST_ASSERT_EQUAL_INT(-1, ent_index_checked(wrong_gen));
    TEST_ASSERT_FALSE(ecs_alive_handle(wrong_gen));

    ecs_entity_t handle = handle_from_index((int)e.idx);
    TEST_ASSERT_EQUAL_UINT32(e.idx, handle.idx);
    TEST_ASSERT_EQUAL_UINT32(e.gen, handle.gen);

    TEST_ASSERT_FLOAT_WITHIN(0.001f, 2.0f, clampf(2.0f, 1.0f, 3.0f));
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 1.0f, clampf(-2.0f, 1.0f, 3.0f));
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 3.0f, clampf(5.0f, 1.0f, 3.0f));
}

void test_cmp_add_trigger_and_phys_body(void)
{
    ecs_entity_t e = ecs_create();
    cmp_add_trigger(e, 2.5f, CMP_MASK(CMP_PLAYER), TRIGGER_MATCH_ALL);

    int idx = ent_index_checked(e);
    TEST_ASSERT_TRUE(idx >= 0);
    TEST_ASSERT_TRUE(ecs_mask[idx] & CMP_MASK(CMP_TRIGGER));
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 2.5f, cmp_trigger[idx].pad);
    TEST_ASSERT_EQUAL_UINT64(CMP_MASK(CMP_PLAYER), cmp_trigger[idx].target_mask);

    cmp_add_position(e, 1.0f, 1.0f);
    cmp_add_size(e, 2.0f, 3.0f);
    cmp_add_phys_body(e, PHYS_DYNAMIC, 1.0f, 1u, 0xFFFFFFFFu);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 1.0f, cmp_phys_body[idx].mass);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 1.0f, cmp_phys_body[idx].inv_mass);
}

void test_cmp_add_size_triggers_create_after_phys_body(void)
{
    ecs_entity_t e = ecs_create();
    cmp_add_phys_body(e, PHYS_DYNAMIC, 2.0f, 1u, 0xFFFFFFFFu);
    cmp_add_position(e, 1.0f, 2.0f);
    cmp_add_size(e, 3.0f, 4.0f);

    TEST_ASSERT_EQUAL_INT(0, g_phys_create_calls);
    int idx = ent_index_checked(e);
    TEST_ASSERT_TRUE(idx >= 0);
    TEST_ASSERT_FALSE(cmp_phys_body[idx].created);
}

void test_cmp_add_sprite_handle_skips_invalid_addref(void)
{
    ecs_entity_t e = ecs_create();
    g_asset_valid_result = false;
    cmp_add_sprite_handle(e, (tex_handle_t){ 1, 1 }, gfx_rect_xywh(0.0f, 0.0f, 1.0f, 1.0f), 0.0f, 0.0f, 0.0f);
    TEST_ASSERT_EQUAL_INT(0, g_asset_addref_calls);
}

void test_cmp_add_nav_intent_and_clear_reset_runtime_fields(void)
{
    ecs_entity_t e = ecs_create();
    cmp_add_position(e, 11.0f, 22.0f);
    cmp_add_nav_intent(e);

    int idx = ent_index_checked(e);
    TEST_ASSERT_TRUE((ecs_mask[idx] & CMP_MASK(CMP_NAV_INTENT)) != 0);
    TEST_ASSERT_EQUAL_INT(NAV_INTENT_NONE, cmp_nav_intent[idx].status);

    cmp_nav_intent[idx].status = NAV_INTENT_ACTIVE;
    cmp_nav_intent[idx].goal_x = 100.0f;
    cmp_nav_intent[idx].goal_y = 200.0f;
    cmp_nav_intent[idx].waypoint_index = 3;
    cmp_nav_intent[idx].fail_count = 9;
    cmp_nav_intent[idx].nav_room_id = 5;
    cmp_nav_intent[idx].nav_exit_room_id = 7;
    cmp_nav_intent[idx].path.point_count = 2;
    cmp_nav_intent_clear(e);

    TEST_ASSERT_EQUAL_INT(NAV_INTENT_NONE, cmp_nav_intent[idx].status);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 11.0f, cmp_nav_intent[idx].goal_x);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 22.0f, cmp_nav_intent[idx].goal_y);
    TEST_ASSERT_EQUAL_INT(0, cmp_nav_intent[idx].waypoint_index);
    TEST_ASSERT_EQUAL_INT(0, cmp_nav_intent[idx].fail_count);
    TEST_ASSERT_EQUAL_INT(-1, cmp_nav_intent[idx].nav_room_id);
    TEST_ASSERT_EQUAL_INT(-1, cmp_nav_intent[idx].nav_exit_room_id);
    TEST_ASSERT_EQUAL_INT(0, cmp_nav_intent[idx].path.point_count);
}

void test_cmp_nav_intent_set_goal_world_only_rearms_when_changed(void)
{
    ecs_entity_t e = ecs_create();
    cmp_add_position(e, 3.0f, 4.0f);

    g_world_subtile_size_value = 0;
    TEST_ASSERT_TRUE(cmp_nav_intent_set_goal_world(e, 32.0f, 64.0f, 90.0f));
    TEST_ASSERT_FALSE(cmp_nav_intent_set_goal_world(e, 32.0f, 64.0f, 90.0f));

    int idx = ent_index_checked(e);
    cmp_nav_intent[idx].status = NAV_INTENT_FAILED;
    cmp_nav_intent[idx].fail_count = 5;
    cmp_nav_intent[idx].repath_timer_sec = 2.0f;
    cmp_nav_intent[idx].stuck_timer_sec = 1.0f;
    TEST_ASSERT_TRUE(cmp_nav_intent_set_goal_world(e, 32.0f, 64.0f, 90.0f));
    TEST_ASSERT_EQUAL_INT(0, cmp_nav_intent[idx].fail_count);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.0f, cmp_nav_intent[idx].repath_timer_sec);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.0f, cmp_nav_intent[idx].stuck_timer_sec);
}

void test_cmp_add_nav_plan_set_goal_and_clear(void)
{
    ecs_entity_t e = ecs_create();
    cmp_add_nav_plan(e, 75.0f);
    int idx = ent_index_checked(e);

    TEST_ASSERT_TRUE((ecs_mask[idx] & CMP_MASK(CMP_NAV_PLAN)) != 0);
    TEST_ASSERT_EQUAL_INT(NAV_GOAL_EXACT_POINT, cmp_nav_plan[idx].goal_rule);
    TEST_ASSERT_FALSE(cmp_nav_plan[idx].route_valid);

    location_point_t goal = location_point_room(2, 40.0f, 50.0f);
    location_point_t invalid_goal = location_point_invalid();
    cmp_nav_plan_set_goal_with_rule(e, goal, NAV_GOAL_EXACT_POINT);
    cmp_nav_plan[idx].route_valid = true;
    cmp_nav_plan_set_goal_with_rule(e, goal, NAV_GOAL_EXACT_POINT);
    TEST_ASSERT_TRUE(cmp_nav_plan[idx].route_valid);

    cmp_nav_plan_set_goal_with_rule(e, goal, NAV_GOAL_REACHABLE_NEAR_POINT);
    TEST_ASSERT_FALSE(cmp_nav_plan[idx].route_valid);
    TEST_ASSERT_EQUAL_INT(NAV_GOAL_REACHABLE_NEAR_POINT, cmp_nav_plan[idx].goal_rule);

    cmp_nav_plan[idx].segment_goal_active = true;
    cmp_nav_plan_clear(e);
    TEST_ASSERT_FALSE(cmp_nav_plan[idx].segment_goal_active);
    TEST_ASSERT_EQUAL_INT(NAV_GOAL_EXACT_POINT, cmp_nav_plan[idx].goal_rule);
    TEST_ASSERT_TRUE(location_point_equals(&cmp_nav_plan[idx].strategic_goal, &invalid_goal));
}

void test_cmp_add_door_initializes_tiles_from_world_map(void)
{
    static uint32_t layer_gids[4] = {
        1u | TILED_FLIPPED_HORIZONTALLY_FLAG, 0u,
        0u, 0u
    };
    static tiled_layer_t layers[1];
    static tiled_animation_t anims[1];
    static tiled_tileset_t tilesets[1];
    static world_map_t map;
    door_tile_xy_t tiles[2] = { {0, 0}, {1, 1} };

    layers[0] = (tiled_layer_t){ .width = 2, .height = 2, .gids = layer_gids };
    anims[0] = (tiled_animation_t){ .total_duration_ms = 120 };
    tilesets[0] = (tiled_tileset_t){ .first_gid = 1, .tilecount = 1, .anims = anims };
    map = (world_map_t){
        .tileset_count = 1, .tilesets = tilesets,
        .layer_count = 1, .layers = layers
    };
    g_world_get_map_ptr = &map;

    ecs_entity_t e = ecs_create();
    cmp_add_door(e, 8.0f, 2, tiles);

    int idx = ent_index_checked(e);
    TEST_ASSERT_EQUAL_INT(2, cmp_door[idx].tile_count);
    TEST_ASSERT_EQUAL_INT(120, cmp_door[idx].primary_anim_total_ms);
    TEST_ASSERT_TRUE(g_world_tile_anim_disable_calls >= 1);
    TEST_ASSERT_TRUE(g_world_set_tile_gid_calls >= 1);
    TEST_ASSERT_EQUAL_INT(1, g_log_warn_calls);
}

void test_sys_effects_tick_begin_clears_fx_and_sprite_flags(void)
{
    ecs_entity_t e = ecs_create();
    cmp_add_sprite_handle(e, (tex_handle_t){2, 3}, gfx_rect_xywh(0.0f, 0.0f, 1.0f, 1.0f), 0.0f, 0.0f, 0.0f);
    int idx = ent_index_checked(e);
    TEST_ASSERT_TRUE(idx >= 0);
    cmp_spr[idx].fx.highlighted = true;
    cmp_spr[idx].fx.front = true;

    input_t in = {0};
    sys_effects_tick_begin_adapt(0.016f, &in);

    TEST_ASSERT_EQUAL_INT(1, g_fx_lines_clear_calls);
    TEST_ASSERT_FALSE(cmp_spr[idx].fx.highlighted);
    TEST_ASSERT_FALSE(cmp_spr[idx].fx.front);
}

void test_sys_billboards_updates_from_proximity_and_filters(void)
{
    ecs_entity_t trigger = ecs_create();
    cmp_add_position(trigger, 0.0f, 0.0f);
    cmp_add_size(trigger, 1.0f, 1.0f);
    cmp_add_trigger(trigger, 0.0f, CMP_MASK(CMP_PLAYER), TRIGGER_MATCH_ALL);
    cmp_add_billboard(trigger, "Hi", 0.0f, 0.0f, BILLBOARD_INACTIVE);

    ecs_entity_t matched = ecs_create();
    cmp_add_position(matched, 0.5f, 0.5f);
    cmp_add_size(matched, 1.0f, 1.0f);
    int matched_idx = ent_index_checked(matched);
    TEST_ASSERT_TRUE(matched_idx >= 0);
    ecs_mask[matched_idx] |= CMP_MASK(CMP_PLAYER);

    input_t in = {0};
    sys_prox_build_adapt(0.0f, &in);
    sys_billboards_adapt(0.0f, &in);

    int trigger_idx = ent_index_checked(trigger);
    TEST_ASSERT_TRUE(trigger_idx >= 0);
    TEST_ASSERT_EQUAL_INT(BILLBOARD_ACTIVE, cmp_billboard[trigger_idx].state);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 1.0f, cmp_billboard[trigger_idx].timer);

    ecs_billboards_clear_filters();
    ecs_billboards_add_filter(billboard_filter_reject_all, NULL);
    sys_billboards_adapt(0.0f, &in);
    TEST_ASSERT_EQUAL_INT(BILLBOARD_INACTIVE, cmp_billboard[trigger_idx].state);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.0f, cmp_billboard[trigger_idx].timer);

    ecs_billboards_clear_filters();
    ecs_billboards_add_filter(NULL, NULL);
}

void test_register_name_hooks_destroy_name_component(void)
{
    ecs_register_name_component_hooks();
    ecs_entity_t e = ecs_create();
    cmp_add_name(e, "named");
    TEST_ASSERT_EQUAL_INT(1, g_name_map_add_calls);

    ecs_destroy(e);
    TEST_ASSERT_EQUAL_INT(0, g_name_map_destroy_calls);
}
