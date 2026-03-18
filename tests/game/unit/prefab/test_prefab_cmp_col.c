#include "unity.h"

#include <stdint.h>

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

static tiled_object_t make_obj(float w, float h)
{
    return (tiled_object_t){
        .id = 1,
        .gid = 0,
        .layer_name = NULL,
        .layer_z = 0,
        .name = NULL,
        .x = 0.0f,
        .y = 0.0f,
        .w = w,
        .h = h,
        .animationtype = NULL,
        .proximity_radius = 0,
        .door_tile_count = 0,
        .door_tiles = {{0}},
        .property_count = 0,
        .properties = NULL,
    };
}

void test_prefab_cmp_col_build_uses_object_w_h_when_missing(void)
{
    prefab_component_t comp = make_comp("COL", NULL, 0);
    tiled_object_t obj = make_obj(100.0f, 50.0f);
    pf_override_ctx_t ovr = { .obj = &obj, .enabled = true };

    pf_component_col_t out = {0};
    TEST_ASSERT_TRUE(pf_component_col_build(&comp, &ovr, &out));
    TEST_ASSERT_EQUAL_FLOAT(50.0f, out.hx);
    TEST_ASSERT_EQUAL_FLOAT(25.0f, out.hy);
}

void test_prefab_cmp_col_build_prefers_prefab_values_then_override_values(void)
{
    prefab_kv_t prefab_props[] = {
        { .name = "hx", .value = "3.0" },
        { .name = "hy", .value = "4.0" },
    };
    prefab_component_t prefab_comp = make_comp("COL", prefab_props, 2);
    tiled_object_t obj = make_obj(100.0f, 50.0f);
    pf_override_ctx_t ovr = { .obj = &obj, .enabled = true };

    pf_component_col_t out = {0};
    TEST_ASSERT_TRUE(pf_component_col_build(&prefab_comp, &ovr, &out));
    TEST_ASSERT_EQUAL_FLOAT(3.0f, out.hx);
    TEST_ASSERT_EQUAL_FLOAT(4.0f, out.hy);

    tiled_property_t obj_props[] = {
        { .name = "COL.hx", .value = "9.0" },
        { .name = "COL.hy", .value = "8.0" },
    };
    obj.properties = obj_props;
    obj.property_count = 2;
    prefab_component_t no_prefab_values = make_comp("COL", NULL, 0);
    out = (pf_component_col_t){0};
    TEST_ASSERT_TRUE(pf_component_col_build(&no_prefab_values, &ovr, &out));
    TEST_ASSERT_EQUAL_FLOAT(9.0f, out.hx);
    TEST_ASSERT_EQUAL_FLOAT(8.0f, out.hy);
}

void test_prefab_cmp_col_build_rejects_null_output(void)
{
    prefab_component_t comp = make_comp("COL", NULL, 0);
    TEST_ASSERT_FALSE(pf_component_col_build(&comp, NULL, NULL));
}

void test_prefab_cmp_col_override_and_apply_paths(void)
{
    pf_component_col_t col = {.hx = 2.0f, .hy = 3.0f};
    tiled_property_t props[] = {
        {.name = "COL.hx", .value = "7"},
    };
    tiled_object_t obj = {
        .w = 20.0f,
        .h = 10.0f,
        .property_count = 1,
        .properties = props,
    };
    pf_override_ctx_t ovr = {.enabled = true, .obj = &obj};
    const pf_component_ops_t* ops = pf_component_col_ops();
    TEST_ASSERT_NOT_NULL(ops->override);
    ops->override(&ovr, &col);
    TEST_ASSERT_EQUAL_FLOAT(7.0f, col.hx);
    TEST_ASSERT_EQUAL_FLOAT(5.0f, col.hy);

    ecs_entity_t e = ecs_create();
    ops->apply(e, &col);
    int idx = ent_index_checked(e);
    TEST_ASSERT_EQUAL_FLOAT(7.0f, cmp_col[idx].hx);
    TEST_ASSERT_EQUAL_FLOAT(5.0f, cmp_col[idx].hy);
}
