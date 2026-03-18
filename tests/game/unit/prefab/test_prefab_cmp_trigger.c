#include "unity.h"

#include <stdint.h>

#include "engine/prefab/components/pf_components_engine.h"
#include "game/ecs/ecs_game.h"
#include "engine/ecs/ecs.h"
#include "engine/ecs/core/ecs_core.h"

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

static tiled_object_t make_obj_with_prop(const char* name, const char* value)
{
    static tiled_property_t props[1];
    props[0] = (tiled_property_t){ .name = (char*)name, .value = (char*)value };
    return (tiled_object_t){
        .id = 1,
        .gid = 0,
        .layer_name = NULL,
        .layer_z = 0,
        .name = NULL,
        .x = 0.0f,
        .y = 0.0f,
        .w = 0.0f,
        .h = 0.0f,
        .animationtype = NULL,
        .proximity_radius = 0,
        .door_tile_count = 0,
        .door_tiles = {{0}},
        .property_count = 1,
        .properties = props,
    };
}

void test_prefab_cmp_trigger_build_uses_object_proximity_radius_when_pad_missing(void)
{
    prefab_kv_t props[] = {
        { .name = "target_mask", .value = "RESOURCE|COL" },
    };
    prefab_component_t comp = make_comp("TRIGGER", props, 1);

    tiled_object_t obj = make_obj_with_prop("proximity_radius", "12.5");
    pf_override_ctx_t ovr = { .obj = &obj, .enabled = true };

    pf_component_trigger_t out = {0};
    TEST_ASSERT_TRUE(pf_component_trigger_build(&comp, &ovr, &out));
    TEST_ASSERT_EQUAL_FLOAT(12.5f, out.pad);
    TEST_ASSERT_TRUE((out.target_mask & CMP_MASK(CMP_RESOURCE)) != 0);
    TEST_ASSERT_TRUE((out.target_mask & CMP_MASK(CMP_COL)) != 0);
}

void test_prefab_cmp_trigger_build_uses_pad_and_match_aliases(void)
{
    prefab_kv_t props[] = {
        { .name = "pad", .value = "3.25" },
        { .name = "target_mask", .value = "0x20" },
        { .name = "match", .value = "or" },
    };
    prefab_component_t comp = make_comp("TRIGGER", props, 3);
    pf_component_trigger_t out = {0};

    TEST_ASSERT_TRUE(pf_component_trigger_build(&comp, NULL, &out));
    TEST_ASSERT_EQUAL_FLOAT(3.25f, out.pad);
    TEST_ASSERT_EQUAL_UINT64(0x20u, out.target_mask);
    TEST_ASSERT_EQUAL_INT(TRIGGER_MATCH_ANY, (int)out.match);
}

void test_prefab_cmp_trigger_build_falls_back_to_object_field_proximity_radius(void)
{
    prefab_component_t comp = make_comp("TRIGGER", NULL, 0);
    tiled_object_t obj = {0};
    obj.proximity_radius = 11;
    pf_override_ctx_t ovr = { .enabled = true, .obj = &obj };
    pf_component_trigger_t out = {0};

    TEST_ASSERT_TRUE(pf_component_trigger_build(&comp, &ovr, &out));
    TEST_ASSERT_EQUAL_FLOAT(11.0f, out.pad);
    TEST_ASSERT_EQUAL_INT(TRIGGER_MATCH_ALL, (int)out.match);
}

void test_prefab_cmp_trigger_build_rejects_null_output(void)
{
    prefab_component_t comp = make_comp("TRIGGER", NULL, 0);
    TEST_ASSERT_FALSE(pf_component_trigger_build(&comp, NULL, NULL));
}

void test_prefab_cmp_trigger_apply_sets_component(void)
{
    ecs_entity_t e = ecs_create();
    pf_component_trigger_t trig = {
        .pad = 2.0f,
        .target_mask = CMP_MASK(CMP_RESOURCE),
        .match = TRIGGER_MATCH_ALL,
    };
    pf_component_trigger_ops()->apply(e, &trig);
    int idx = ent_index_checked(e);
    TEST_ASSERT_TRUE((ecs_mask[idx] & CMP_MASK(CMP_TRIGGER)) != 0);
    TEST_ASSERT_EQUAL_FLOAT(2.0f, cmp_trigger[idx].pad);
}
