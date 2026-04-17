#include "unity.h"

#include "engine/ecs/ecs.h"
#include "engine/ecs/core/ecs_core.h"
#include "game/ecs/ecs_game.h"
#include "game/prefab/pf_components_game.h"

static prefab_component_t make_comp(const char* type_name, prefab_kv_t* props, size_t prop_count)
{
    return (prefab_component_t){
        .id = ECS_MAX_COMPONENTS,
        .type_name = (char*)type_name,
        .props = props,
        .prop_count = prop_count,
        .override_after_spawn = false,
    };
}

typedef struct {
    role_t   role;
    const char* base_name;
    /* Extra slack so the real cfg struct can grow without breaking these
       tests that pass their own buffer through build(). */
    float       pad0;
    float       pad1;
    float       pad2;
    float       pad3;
} test_pf_component_ai_role_cfg_t;

void test_prefab_cmp_game_parse_resource_alias_and_apply(void)
{
    prefab_kv_t props[] = {{.name = "resource", .value = "metal"}};
    prefab_component_t comp = make_comp("RESOURCE", props, 1);
    pf_component_resource_t out = {0};
    TEST_ASSERT_TRUE(pf_component_resource_build(&comp, NULL, &out));
    TEST_ASSERT_EQUAL_INT(RESOURCE_TYPE_FERUS, out.type);

    ecs_entity_t e = ecs_create();
    pf_component_resource_ops()->apply(e, &out);
    TEST_ASSERT_EQUAL_INT(RESOURCE_TYPE_FERUS, cmp_resource_type[ent_index_checked(e)]);
}

void test_prefab_cmp_game_parse_storage_build_and_apply(void)
{
    prefab_kv_t props[] = {
        {.name = "capacity", .value = "7"},
        {.name = "initial_each", .value = "1"},
        {.name = "initial_item", .value = "PlasticBottle"},
        {.name = "initial_item_count", .value = "2"},
    };
    prefab_component_t comp = make_comp("STORAGE", props, 4);
    pf_component_storage_t out = {0};
    TEST_ASSERT_TRUE(pf_component_storage_build(&comp, NULL, &out));
    TEST_ASSERT_TRUE(out.has_capacity);
    TEST_ASSERT_EQUAL_INT(7, out.capacity);

    ecs_entity_t e = ecs_create();
    pf_component_storage_ops()->apply(e, &out);
    int idx = ent_index_checked(e);
    TEST_ASSERT_EQUAL_INT(7, cmp_storage[idx].capacity);
}

void test_prefab_cmp_game_parse_recycle_bin_defaults_and_apply(void)
{
    prefab_component_t comp = make_comp("RECYCLE_BIN", NULL, 0);
    pf_component_recycle_bin_t out = {0};
    TEST_ASSERT_TRUE(pf_component_recycle_bin_build(&comp, NULL, &out));
    TEST_ASSERT_EQUAL_INT(RESOURCE_TYPE_PLASTIC, out.type);

    ecs_entity_t e = ecs_create();
    pf_component_recycle_bin_ops()->apply(e, &out);
    TEST_ASSERT_EQUAL_INT(RESOURCE_TYPE_PLASTIC, cmp_recycle_bin[ent_index_checked(e)].type);
}

void test_prefab_cmp_game_parse_conveyor_aliases_and_apply(void)
{
    prefab_kv_t props[] = {
        {.name = "direction", .value = "west"},
        {.name = "speed", .value = "9"},
        {.name = "disable_player_input", .value = "0"},
    };
    prefab_component_t comp = make_comp("CONVEYOR", props, 3);
    pf_component_conveyor_t out = {0};
    TEST_ASSERT_TRUE(pf_component_conveyor_build(&comp, NULL, &out));
    TEST_ASSERT_EQUAL_INT(DIR_WEST, out.direction);
    TEST_ASSERT_FALSE(out.block_player_input);

    ecs_entity_t e = ecs_create();
    pf_component_conveyor_ops()->apply(e, &out);
    int idx = ent_index_checked(e);
    TEST_ASSERT_EQUAL_INT(DIR_WEST, cmp_conveyor[idx].direction);
    TEST_ASSERT_EQUAL_FLOAT(9.0f, cmp_conveyor[idx].speed);
}

void test_prefab_cmp_game_parse_noise_maker_state_parse_and_apply(void)
{
    prefab_kv_t props[] = {
        {.name = "initial_state", .value = "active"},
        {.name = "room_hops", .value = "4"},
    };
    prefab_component_t comp = make_comp("NOISE_MAKER", props, 2);
    pf_component_noise_maker_t out = {0};
    TEST_ASSERT_TRUE(pf_component_noise_maker_build(&comp, NULL, &out));
    TEST_ASSERT_EQUAL_INT(NOISE_MAKER_STATE_ACTIVE, out.initial_state);
    TEST_ASSERT_EQUAL_INT(4, out.room_hops);

    ecs_entity_t e = ecs_create();
    pf_component_noise_maker_ops()->apply(e, &out);
    TEST_ASSERT_EQUAL_INT(NOISE_MAKER_STATE_ACTIVE, cmp_noise_maker[ent_index_checked(e)].state);
}

void test_prefab_cmp_game_parse_liftable_and_grav_gun_apply_paths(void)
{
    prefab_kv_t props[] = {
        {.name = "pickup_radius", .value = "3"},
        {.name = "max_speed", .value = "12"},
    };
    prefab_component_t comp = make_comp("LIFTABLE", props, 2);
    pf_component_grav_gun_t out = {0};
    TEST_ASSERT_TRUE(pf_component_grav_gun_build(&comp, NULL, &out));
    TEST_ASSERT_TRUE(out.has_pickup_radius);
    TEST_ASSERT_TRUE(out.has_max_speed);

    ecs_entity_t e1 = ecs_create();
    pf_component_liftable_ops()->apply(e1, &out);
    int idx1 = ent_index_checked(e1);
    TEST_ASSERT_EQUAL_FLOAT(3.0f, cmp_liftable[idx1].pickup_radius);
    TEST_ASSERT_EQUAL_FLOAT(12.0f, cmp_liftable[idx1].max_speed);

    ecs_entity_t e2 = ecs_create();
    pf_component_grav_gun_ops()->apply(e2, &out);
    TEST_ASSERT_TRUE((ecs_mask[ent_index_checked(e2)] & CMP_MASK(CMP_GRAV_GUN)) != 0);
}

void test_prefab_cmp_game_parse_ai_sight_hearing_patrol_role_apply(void)
{
    prefab_kv_t sight_props[] = {
        {.name = "sight_range", .value = "44"},
        {.name = "target_mask", .value = "PLAYER|RESOURCE"},
        {.name = "room_chase", .value = "0"},
    };
    pf_component_ai_sight_t sight = {0};
    prefab_component_t sight_comp = make_comp("AI_SIGHT", sight_props, 3);
    TEST_ASSERT_TRUE(pf_component_ai_sight_build(&sight_comp, NULL, &sight));
    TEST_ASSERT_FALSE(sight.room_chase);
    ecs_entity_t e = ecs_create();
    pf_component_ai_sight_ops()->apply(e, &sight);
    TEST_ASSERT_EQUAL_FLOAT(44.0f, cmp_ai_sight[ent_index_checked(e)].sight_range);

    prefab_kv_t hearing_props[] = {{.name = "hear_doors", .value = "1"}};
    pf_component_ai_hearing_t hearing = {0};
    prefab_component_t hearing_comp = make_comp("AI_HEARING", hearing_props, 1);
    TEST_ASSERT_TRUE(pf_component_ai_hearing_build(&hearing_comp, NULL, &hearing));
    TEST_ASSERT_TRUE(hearing.hear_doors);

    prefab_kv_t patrol_props[] = {{.name = "patrol_hops", .value = "5"}};
    pf_component_ai_patrol_t patrol = {0};
    prefab_component_t patrol_comp = make_comp("AI_PATROL", patrol_props, 1);
    TEST_ASSERT_TRUE(pf_component_ai_patrol_build(&patrol_comp, NULL, &patrol));
    TEST_ASSERT_EQUAL_INT(5, patrol.patrol_hops);

    prefab_kv_t role_props[] = {
        {.name = "role", .value = "drone"},
        {.name = "base_name", .value = "base"},
    };
    test_pf_component_ai_role_cfg_t role = {0};
    role.role = ROLE_NONE;
    prefab_component_t role_comp = make_comp("ROLE", role_props, 2);
    TEST_ASSERT_TRUE(pf_component_role_ops()->build(&role_comp, NULL, &role));
    TEST_ASSERT_EQUAL_INT(ROLE_DRONE, role.role);
}

void test_prefab_cmp_game_parse_ai_role_drone_requires_base_name(void)
{
    prefab_kv_t props[] = {{.name = "role", .value = "drone"}};
    test_pf_component_ai_role_cfg_t role = {0};
    role.role = ROLE_NONE;
    prefab_component_t comp = make_comp("ROLE", props, 1);
    TEST_ASSERT_FALSE(pf_component_role_ops()->build(&comp, NULL, &role));
}

void test_prefab_cmp_game_parse_ai_hearing_defaults_and_ops(void)
{
    pf_component_ai_hearing_t hearing = {0};
    prefab_component_t comp = make_comp("AI_HEARING", NULL, 0);
    TEST_ASSERT_TRUE(pf_component_ai_hearing_build(&comp, NULL, &hearing));
    TEST_ASSERT_EQUAL_FLOAT(200.0f, hearing.hearing_range);
    TEST_ASSERT_FALSE(hearing.hear_doors);
    TEST_ASSERT_EQUAL_FLOAT(200.0f, hearing.hear_doors_radius);

    ecs_entity_t e = ecs_create();
    pf_component_ai_hearing_ops()->apply(e, &hearing);
    int idx = ent_index_checked(e);
    TEST_ASSERT_TRUE((ecs_mask[idx] & CMP_MASK(CMP_AI_HEARING)) != 0);
}

void test_prefab_cmp_game_parse_ai_sight_invalid_target_mask_falls_back(void)
{
    prefab_kv_t props[] = {
        {.name = "target_mask", .value = "NOT_A_COMPONENT"},
        {.name = "room_chase", .value = "true"},
    };
    pf_component_ai_sight_t sight = {0};
    prefab_component_t comp = make_comp("AI_SIGHT", props, 2);
    TEST_ASSERT_TRUE(pf_component_ai_sight_build(&comp, NULL, &sight));
    TEST_ASSERT_EQUAL_UINT64(0u, sight.target_mask);
    TEST_ASSERT_TRUE(sight.room_chase);
}

void test_prefab_cmp_game_parse_ai_role_mech_and_apply(void)
{
    prefab_kv_t props[] = {{.name = "role", .value = "mech"}};
    test_pf_component_ai_role_cfg_t role = {0};
    role.role = ROLE_NONE;
    prefab_component_t comp = make_comp("ROLE", props, 1);
    TEST_ASSERT_TRUE(pf_component_role_ops()->build(&comp, NULL, &role));
    TEST_ASSERT_EQUAL_INT(ROLE_MECH, role.role);
}

void test_prefab_cmp_game_parse_ai_task_build_rejects_null_out(void)
{
    prefab_component_t comp = make_comp("AI_TASK", NULL, 0);
    TEST_ASSERT_FALSE(pf_component_ai_task_build(&comp, NULL, NULL));
}

void test_prefab_cmp_game_parse_ai_role_drone_build_captures_base_name(void)
{
    prefab_kv_t props[] = {
        {.name = "role", .value = "drone"},
        {.name = "base_name", .value = "base-a"},
    };
    prefab_component_t comp = make_comp("ROLE", props, 2);
    test_pf_component_ai_role_cfg_t role = {0};
    TEST_ASSERT_TRUE(pf_component_role_ops()->build(&comp, NULL, &role));
    TEST_ASSERT_EQUAL_INT(ROLE_DRONE, role.role);
    TEST_ASSERT_EQUAL_STRING("base-a", role.base_name);
}

void test_prefab_cmp_game_parse_ai_patrol_apply_and_ops(void)
{
    pf_component_ai_patrol_t patrol = {
        .patrol_hops = 2,
        .patrol_pause_min_sec = 1.5f,
        .patrol_pause_max_sec = 3.5f,
    };
    ecs_entity_t e = ecs_create();
    pf_component_ai_patrol_ops()->apply(e, &patrol);
    int idx = ent_index_checked(e);
    TEST_ASSERT_TRUE((ecs_mask[idx] & CMP_MASK(CMP_AI_PATROL)) != 0);
    TEST_ASSERT_EQUAL_INT(2, cmp_ai_patrol[idx].patrol_hops);
}
