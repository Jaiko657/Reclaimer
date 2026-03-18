#include "unity.h"

#include <stdbool.h>
#include <stdint.h>

#include "engine/prefab/components/pf_component_helpers.h"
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

void test_prefab_parse_int_parses_decimal_and_hex(void)
{
    int v = 0;
    TEST_ASSERT_TRUE(pf_parse_int("123", &v));
    TEST_ASSERT_EQUAL_INT(123, v);

    v = 0;
    TEST_ASSERT_TRUE(pf_parse_int("0x10", &v));
    TEST_ASSERT_EQUAL_INT(16, v);
}

void test_prefab_parse_int_rejects_invalid(void)
{
    int v = 7;
    TEST_ASSERT_FALSE(pf_parse_int(NULL, &v));
    TEST_ASSERT_FALSE(pf_parse_int("nope", &v));
}

void test_prefab_parse_mask_parses_names_and_sets_out_ok(void)
{
    bool ok = false;
    ComponentMask mask = pf_parse_mask("RESOURCE|COL", &ok);
    TEST_ASSERT_TRUE(ok);
    TEST_ASSERT_TRUE((mask & CMP_MASK(CMP_RESOURCE)) != 0);
    TEST_ASSERT_TRUE((mask & CMP_MASK(CMP_COL)) != 0);
}

void test_prefab_parse_mask_accepts_commas_spaces_and_numeric_fallback(void)
{
    bool ok = false;
    ComponentMask mask = pf_parse_mask(" RESOURCE , COL ", &ok);
    TEST_ASSERT_TRUE(ok);
    TEST_ASSERT_TRUE((mask & CMP_MASK(CMP_RESOURCE)) != 0);
    TEST_ASSERT_TRUE((mask & CMP_MASK(CMP_COL)) != 0);

    ok = false;
    mask = pf_parse_mask("0x3", &ok);
    TEST_ASSERT_TRUE(ok);
    TEST_ASSERT_EQUAL_UINT64(0x3u, mask);
}

void test_prefab_parse_mask_invalid_sets_out_ok_false(void)
{
    bool ok = true;
    ComponentMask mask = pf_parse_mask("NOT_A_COMPONENT", &ok);
    TEST_ASSERT_FALSE(ok);
    TEST_ASSERT_EQUAL_UINT64(0u, mask);
}

void test_prefab_parse_float_and_facing_cover_success_and_fallback(void)
{
    float value = 0.0f;
    TEST_ASSERT_TRUE(pf_parse_float("3.5", &value));
    TEST_ASSERT_EQUAL_FLOAT(3.5f, value);
    TEST_ASSERT_FALSE(pf_parse_float(NULL, &value));
    TEST_ASSERT_FALSE(pf_parse_float("bad", &value));

    TEST_ASSERT_EQUAL_INT(DIR_NORTHWEST, (int)pf_parse_facing("northwest", DIR_SOUTH));
    TEST_ASSERT_EQUAL_INT(DIR_EAST, (int)pf_parse_facing("E", DIR_SOUTH));
    TEST_ASSERT_EQUAL_INT(DIR_SOUTH, (int)pf_parse_facing("unknown", DIR_SOUTH));
    TEST_ASSERT_EQUAL_INT(DIR_WEST, (int)pf_parse_facing(NULL, DIR_WEST));
}

void test_prefab_find_prop_and_combined_value_prefer_object_override(void)
{
    prefab_kv_t props[] = {
        { .name = "x", .value = "10" },
        { .name = "y", .value = "20" },
    };
    prefab_component_t comp = make_comp("POS", props, 2);
    tiled_property_t obj_props[] = {
        { .name = "POS.x", .value = "55" },
    };
    tiled_object_t obj = {
        .property_count = 1,
        .properties = obj_props,
    };
    pf_override_ctx_t ovr = { .enabled = true, .obj = &obj };

    TEST_ASSERT_EQUAL_STRING("10", pf_find_prop(&comp, "x"));
    TEST_ASSERT_NULL(pf_find_prop(&comp, "missing"));
    TEST_ASSERT_NULL(pf_find_prop(NULL, "x"));
    TEST_ASSERT_NULL(pf_find_prop(&comp, NULL));

    TEST_ASSERT_EQUAL_STRING("55", pf_override_value(&comp, &ovr, "x"));
    TEST_ASSERT_EQUAL_STRING("55", pf_combined_value(&comp, &ovr, "x"));
    TEST_ASSERT_EQUAL_STRING("20", pf_combined_value(&comp, &ovr, "y"));
}

void test_prefab_object_position_default_handles_object_and_tile_coordinates(void)
{
    gfx_vec2 none = pf_object_position_default(NULL);
    TEST_ASSERT_EQUAL_FLOAT(0.0f, none.x);
    TEST_ASSERT_EQUAL_FLOAT(0.0f, none.y);

    tiled_object_t regular_obj = {
        .x = 10.0f,
        .y = 20.0f,
        .w = 8.0f,
        .h = 6.0f,
        .gid = 0u,
    };
    gfx_vec2 regular = pf_object_position_default(&regular_obj);
    TEST_ASSERT_EQUAL_FLOAT(14.0f, regular.x);
    TEST_ASSERT_EQUAL_FLOAT(23.0f, regular.y);

    tiled_object_t tile_obj = {
        .x = 10.0f,
        .y = 20.0f,
        .w = 8.0f,
        .h = 6.0f,
        .gid = 2u,
    };
    gfx_vec2 tile = pf_object_position_default(&tile_obj);
    TEST_ASSERT_EQUAL_FLOAT(14.0f, tile.x);
    TEST_ASSERT_EQUAL_FLOAT(17.0f, tile.y);
}

void test_prefab_object_prop_only_uses_namespaced_then_plain_key(void)
{
    tiled_property_t props[] = {
        { .name = "POS.x", .value = "7" },
        { .name = "y", .value = "8" },
    };
    tiled_object_t obj = {
        .property_count = 2,
        .properties = props,
    };
    pf_override_ctx_t ovr = { .enabled = true, .obj = &obj };

    TEST_ASSERT_EQUAL_STRING("7", pf_object_prop_only(&ovr, "POS", "x"));
    TEST_ASSERT_EQUAL_STRING("8", pf_object_prop_only(&ovr, "POS", "y"));
    TEST_ASSERT_NULL(pf_object_prop_only(&ovr, "POS", "missing"));
    TEST_ASSERT_NULL(pf_object_prop_only(NULL, "POS", "x"));
    TEST_ASSERT_NULL(pf_object_prop_only(&ovr, NULL, "x"));
    TEST_ASSERT_NULL(pf_object_prop_only(&ovr, "POS", NULL));
}
