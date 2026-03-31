#include "unity.h"

#include "engine/ecs/ecs.h"
#include "game/ecs/ecs_game.h"
#include "engine/world/world_map.h"
#include "game/services/navigation/location_point.h"

void ecs_component_role_register(void);
void ecs_component_grav_gun_register(void);
void ecs_component_liftable_register(void);
void ecs_component_nav_intent_register(void);
void ecs_component_nav_plan_register(void);
void ecs_component_doors_register(void);

static void init_runtime_components(void)
{
    ecs_init();
    ecs_component_role_register();
    ecs_component_grav_gun_register();
    ecs_component_liftable_register();
    ecs_component_nav_intent_register();
    ecs_component_nav_plan_register();
    ecs_component_doors_register();
}

void test_prefab_runtime_nav_intent_set_goal_and_clear(void)
{
    init_runtime_components();
    ecs_entity_t e = ecs_create();
    cmp_add_position(e, 4.0f, 9.0f);

    TEST_ASSERT_TRUE(cmp_nav_intent_set_goal_world(e, 32.0f, 64.0f, 90.0f));
    int idx = ent_index_checked(e);
    TEST_ASSERT_TRUE((ecs_mask[idx] & CMP_MASK(CMP_NAV_INTENT)) != 0);
    TEST_ASSERT_EQUAL_INT(NAV_INTENT_PENDING, cmp_nav_intent[idx].status);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 32.0f, cmp_nav_intent[idx].goal_x);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 64.0f, cmp_nav_intent[idx].goal_y);

    TEST_ASSERT_FALSE(cmp_nav_intent_set_goal_world(e, 32.0f, 64.0f, 90.0f));

    cmp_nav_intent[idx].status = NAV_INTENT_FAILED;
    cmp_nav_intent[idx].fail_count = 7;
    TEST_ASSERT_TRUE(cmp_nav_intent_set_goal_world(e, 32.0f, 64.0f, 90.0f));
    TEST_ASSERT_EQUAL_INT(0, cmp_nav_intent[idx].fail_count);

    cmp_nav_intent_clear(e);
    TEST_ASSERT_EQUAL_INT(NAV_INTENT_NONE, cmp_nav_intent[idx].status);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 4.0f, cmp_nav_intent[idx].goal_x);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 9.0f, cmp_nav_intent[idx].goal_y);
    world_shutdown();
    ecs_shutdown();
}

void test_prefab_runtime_nav_plan_set_goal_and_clear(void)
{
    init_runtime_components();
    ecs_entity_t e = ecs_create();
    cmp_add_nav_plan(e, 80.0f);
    int idx = ent_index_checked(e);
    location_point_t goal = location_point_room(2, 40.0f, 50.0f);
    location_point_t invalid_goal = location_point_invalid();

    TEST_ASSERT_TRUE((ecs_mask[idx] & CMP_MASK(CMP_NAV_PLAN)) != 0);
    TEST_ASSERT_EQUAL_INT(NAV_GOAL_EXACT_POINT, cmp_nav_plan[idx].goal_rule);

    cmp_nav_plan_set_goal_with_rule(e, goal, NAV_GOAL_EXACT_POINT);
    TEST_ASSERT_TRUE(location_point_equals(&cmp_nav_plan[idx].strategic_goal, &goal));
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
    world_shutdown();
    ecs_shutdown();
}

void test_prefab_runtime_destroy_grav_gun_and_liftable_clears_player_refs(void)
{
    init_runtime_components();
    ecs_entity_t player = ecs_create();
    ecs_entity_t gun = ecs_create();
    ecs_entity_t liftable = ecs_create();

    cmp_add_role(player, ROLE_PLAYER);
    cmp_add_grav_gun(gun);
    cmp_add_liftable(liftable);
    cmp_role[player.idx].transient.player.held_gun = gun;
    cmp_role[player.idx].transient.player.held_liftable = liftable;
    cmp_role[player.idx].transient.player.currently_holding = PLAYER_HOLDING_GRAV_GUN;

    ecs_destroy(gun);
    TEST_ASSERT_EQUAL_UINT32(ecs_null().idx, cmp_role[player.idx].transient.player.held_gun.idx);
    TEST_ASSERT_EQUAL_UINT32(ecs_null().gen, cmp_role[player.idx].transient.player.held_gun.gen);
    TEST_ASSERT_EQUAL_INT(PLAYER_HOLDING_NOTHING, cmp_role[player.idx].transient.player.currently_holding);

    ecs_destroy(liftable);
    TEST_ASSERT_EQUAL_UINT32(ecs_null().idx, cmp_role[player.idx].transient.player.held_liftable.idx);
    TEST_ASSERT_EQUAL_UINT32(ecs_null().gen, cmp_role[player.idx].transient.player.held_liftable.gen);
    world_shutdown();
    ecs_shutdown();
}

void test_prefab_runtime_door_with_loaded_map_executes_tile_init_path(void)
{
    init_runtime_components();
    TEST_ASSERT_TRUE(world_load_from_tmx("tests/assets/maps/small.tmx", NULL));

    ecs_entity_t e = ecs_create();
    door_tile_xy_t tiles[2] = { {0, 0}, {999, 999} };
    cmp_add_door(e, 6.0f, 2, tiles);

    int idx = ent_index_checked(e);
    TEST_ASSERT_TRUE((ecs_mask[idx] & CMP_MASK(CMP_DOOR)) != 0);
    TEST_ASSERT_EQUAL_INT(2, cmp_door[idx].tile_count);
    TEST_ASSERT_EQUAL_INT(DOOR_CLOSED, cmp_door[idx].state);
    TEST_ASSERT_TRUE(cmp_door[idx].primary_anim_total_ms >= 0);
    world_shutdown();
    ecs_shutdown();
}
