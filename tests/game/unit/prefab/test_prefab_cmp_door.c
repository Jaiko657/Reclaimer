#include "unity.h"

#include <stdint.h>

#include "game/prefab/pf_components_game.h"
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

void test_prefab_cmp_door_build_parses_tiles_string(void)
{
    prefab_kv_t props[] = {
        { .name = "proximity_radius", .value = "12" },
        { .name = "door_tiles", .value = "1,2;3,4" },
    };
    prefab_component_t comp = make_comp("DOOR", props, 2);

    pf_component_door_t out = {0};
    TEST_ASSERT_TRUE(pf_component_door_build(&comp, NULL, &out));
    TEST_ASSERT_EQUAL_FLOAT(12.0f, out.prox_radius);
    TEST_ASSERT_EQUAL_UINT32(2, (uint32_t)out.tiles.size);
    TEST_ASSERT_EQUAL_INT(1, out.tiles.data[0].x);
    TEST_ASSERT_EQUAL_INT(2, out.tiles.data[0].y);
    TEST_ASSERT_EQUAL_INT(3, out.tiles.data[1].x);
    TEST_ASSERT_EQUAL_INT(4, out.tiles.data[1].y);

    pf_component_door_free(&out);
}

void test_prefab_cmp_door_build_rejects_malformed_tiles(void)
{
    prefab_kv_t props[] = {
        { .name = "door_tiles", .value = "1,2;bad" },
    };
    prefab_component_t comp = make_comp("DOOR", props, 1);
    pf_component_door_t out = {0};
    TEST_ASSERT_TRUE(pf_component_door_build(&comp, NULL, &out));
    TEST_ASSERT_EQUAL_UINT32(1, (uint32_t)out.tiles.size);
    pf_component_door_free(&out);
}

void test_prefab_cmp_door_build_reads_object_fallback_and_locked(void)
{
    static tiled_property_t obj_props[] = {
        {.name = "proximity_radius", .value = "9"},
        {.name = "locked", .value = "true"},
    };
    tiled_object_t obj = {
        .door_tile_count = 2,
        .door_tiles = {{5, 6}, {7, 8}},
        .property_count = 2,
        .properties = obj_props,
    };
    pf_override_ctx_t ovr = {.obj = &obj, .enabled = true};
    prefab_component_t comp = make_comp("DOOR", NULL, 0);
    pf_component_door_t out = {0};
    TEST_ASSERT_TRUE(pf_component_door_build(&comp, &ovr, &out));
    TEST_ASSERT_EQUAL_FLOAT(9.0f, out.prox_radius);
    TEST_ASSERT_TRUE(out.locked);
    TEST_ASSERT_EQUAL_UINT32(2, (uint32_t)out.tiles.size);
    TEST_ASSERT_EQUAL_INT(5, out.tiles.data[0].x);
    TEST_ASSERT_EQUAL_INT(8, out.tiles.data[1].y);
    pf_component_door_free(&out);
}

void test_prefab_cmp_door_free_is_safe_for_null(void)
{
    pf_component_door_free(NULL);
}

void test_prefab_cmp_door_build_fails_when_no_tiles_available(void)
{
    prefab_kv_t props[] = {
        {.name = "locked", .value = "no"},
    };
    prefab_component_t comp = make_comp("DOOR", props, 1);
    pf_component_door_t out = {0};
    TEST_ASSERT_FALSE(pf_component_door_build(&comp, NULL, &out));
    TEST_ASSERT_FALSE(out.locked);
    pf_component_door_free(&out);
}

void test_prefab_cmp_door_apply_sets_door_and_lock_state(void)
{
    ecs_entity_t e = ecs_create();
    pf_component_door_t cfg = {
        .prox_radius = 6.0f,
        .locked = true,
    };
    DA_APPEND(&cfg.tiles, ((door_tile_xy_t){1, 2}));
    DA_APPEND(&cfg.tiles, ((door_tile_xy_t){3, 4}));
    pf_component_door_ops()->apply(e, &cfg);

    int idx = ent_index_checked(e);
    TEST_ASSERT_TRUE((ecs_mask[idx] & CMP_MASK(CMP_DOOR)) != 0);
    TEST_ASSERT_TRUE(cmp_door[idx].locked);
    TEST_ASSERT_EQUAL_INT(2, cmp_door[idx].tile_count);
    pf_component_door_free(&cfg);
}

void test_prefab_cmp_door_apply_and_free_component_wrapper(void)
{
    ecs_entity_t e = ecs_create();
    pf_component_door_t cfg = {
        .prox_radius = 2.0f,
        .locked = false,
    };
    pf_component_door_ops()->apply(e, &cfg);
    int idx = ent_index_checked(e);
    TEST_ASSERT_TRUE((ecs_mask[idx] & CMP_MASK(CMP_DOOR)) != 0);

    DA_APPEND(&cfg.tiles, ((door_tile_xy_t){9, 9}));
    pf_component_door_ops()->free(&cfg);
    TEST_ASSERT_EQUAL_UINT32(0u, (uint32_t)cfg.tiles.size);
}
