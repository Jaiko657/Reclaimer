#include "unity.h"

#include "engine/prefab/components/pf_components_engine.h"
#include "engine/ecs/ecs.h"
#include "engine/ecs/core/ecs_core.h"
#include "game/ecs/ecs_game.h"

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

void test_prefab_cmp_vel_build_parses_xy_and_dir(void)
{
    prefab_kv_t props[] = {
        { .name = "x", .value = "3" },
        { .name = "y", .value = "4" },
        { .name = "dir", .value = "north" },
    };
    prefab_component_t comp = make_comp("VEL", props, 3);

    pf_component_vel_t out = {0};
    TEST_ASSERT_TRUE(pf_component_vel_build(&comp, NULL, &out));
    TEST_ASSERT_EQUAL_FLOAT(3.0f, out.x);
    TEST_ASSERT_EQUAL_FLOAT(4.0f, out.y);
    TEST_ASSERT_EQUAL_INT(DIR_NORTH, (int)out.dir);
}

void test_prefab_cmp_vel_build_defaults_dir_to_south(void)
{
    prefab_kv_t props[] = {
        { .name = "x", .value = "1" },
        { .name = "y", .value = "2" },
    };
    prefab_component_t comp = make_comp("VEL", props, 2);

    pf_component_vel_t out = {0};
    TEST_ASSERT_TRUE(pf_component_vel_build(&comp, NULL, &out));
    TEST_ASSERT_EQUAL_INT(DIR_SOUTH, (int)out.dir);
}

void test_prefab_cmp_vel_build_parses_positive_speed_and_ignores_invalid(void)
{
    prefab_kv_t with_speed[] = {
        { .name = "x", .value = "1" },
        { .name = "y", .value = "2" },
        { .name = "speed", .value = "4.5" },
        { .name = "dir", .value = "west" },
    };
    prefab_component_t comp_with_speed = make_comp("VEL", with_speed, 4);
    pf_component_vel_t out = {0};
    TEST_ASSERT_TRUE(pf_component_vel_build(&comp_with_speed, NULL, &out));
    TEST_ASSERT_EQUAL_FLOAT(4.5f, out.move_speed);
    TEST_ASSERT_EQUAL_INT(DIR_WEST, (int)out.dir);

    prefab_kv_t invalid_speed[] = {
        { .name = "speed", .value = "-2.0" },
        { .name = "dir", .value = "unknown" },
    };
    prefab_component_t comp_invalid_speed = make_comp("VEL", invalid_speed, 2);
    out = (pf_component_vel_t){0};
    TEST_ASSERT_TRUE(pf_component_vel_build(&comp_invalid_speed, NULL, &out));
    TEST_ASSERT_EQUAL_FLOAT(0.0f, out.move_speed);
    TEST_ASSERT_EQUAL_INT(DIR_SOUTH, (int)out.dir);
}

void test_prefab_cmp_vel_build_rejects_null_output(void)
{
    prefab_component_t comp = make_comp("VEL", NULL, 0);
    TEST_ASSERT_FALSE(pf_component_vel_build(&comp, NULL, NULL));
}

void test_prefab_cmp_vel_apply_sets_velocity_and_optional_move_speed(void)
{
    ecs_entity_t e = ecs_create();
    pf_component_vel_t with_speed = {
        .x = 3.0f,
        .y = -4.0f,
        .dir = DIR_NORTH,
        .move_speed = 8.0f,
    };
    pf_component_vel_ops()->apply(e, &with_speed);
    int idx = ent_index_checked(e);
    TEST_ASSERT_EQUAL_FLOAT(3.0f, cmp_vel[idx].x);
    TEST_ASSERT_EQUAL_FLOAT(-4.0f, cmp_vel[idx].y);
    TEST_ASSERT_EQUAL_INT(DIR_NORTH, (int)cmp_vel[idx].facing.rawDir);
    TEST_ASSERT_EQUAL_FLOAT(8.0f, cmp_vel[idx].move_speed);

    ecs_entity_t e2 = ecs_create();
    pf_component_vel_t no_speed = {
        .x = 1.0f,
        .y = 2.0f,
        .dir = DIR_SOUTH,
        .move_speed = 0.0f,
    };
    pf_component_vel_ops()->apply(e2, &no_speed);
    int idx2 = ent_index_checked(e2);
    TEST_ASSERT_EQUAL_FLOAT(0.0f, cmp_vel[idx2].move_speed);
}
