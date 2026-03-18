#include "unity.h"

#include "engine/prefab/components/pf_components_engine.h"
#include "engine/ecs/ecs.h"
#include "engine/ecs/core/ecs_core.h"
#include "game/ecs/ecs_game.h"

static prefab_component_t make_comp(prefab_kv_t* props, size_t prop_count)
{
    return (prefab_component_t){
        .id = ECS_MAX_COMPONENTS,
        .type_name = (char*)"NAME",
        .props = props,
        .prop_count = prop_count,
        .override_after_spawn = false,
    };
}

void test_prefab_cmp_name_build_prefers_object_name(void)
{
    prefab_kv_t props[] = {
        { .name = "value", .value = "prefab_name" },
    };
    tiled_object_t obj = {
        .name = (char*)"tmx_name",
    };
    pf_override_ctx_t ovr = { .enabled = true, .obj = &obj };
    prefab_component_t comp = make_comp(props, 1);

    pf_component_name_t out = {0};
    TEST_ASSERT_TRUE(pf_component_name_build(&comp, &ovr, &out));
    TEST_ASSERT_EQUAL_STRING("tmx_name", out.name);
}

void test_prefab_cmp_name_build_uses_value_then_name_fields(void)
{
    prefab_kv_t value_props[] = {
        { .name = "value", .value = "via_value" },
    };
    prefab_component_t value_comp = make_comp(value_props, 1);
    pf_component_name_t out = {0};
    TEST_ASSERT_TRUE(pf_component_name_build(&value_comp, NULL, &out));
    TEST_ASSERT_EQUAL_STRING("via_value", out.name);

    prefab_kv_t name_props[] = {
        { .name = "name", .value = "via_name" },
    };
    prefab_component_t name_comp = make_comp(name_props, 1);
    out = (pf_component_name_t){0};
    TEST_ASSERT_TRUE(pf_component_name_build(&name_comp, NULL, &out));
    TEST_ASSERT_EQUAL_STRING("via_name", out.name);
}

void test_prefab_cmp_name_build_rejects_missing_or_empty_name(void)
{
    prefab_component_t comp = make_comp(NULL, 0);
    pf_component_name_t out = {0};
    TEST_ASSERT_FALSE(pf_component_name_build(&comp, NULL, &out));

    tiled_object_t obj = {
        .name = (char*)"",
    };
    pf_override_ctx_t ovr = { .enabled = true, .obj = &obj };
    TEST_ASSERT_FALSE(pf_component_name_build(&comp, &ovr, &out));
    TEST_ASSERT_FALSE(pf_component_name_build(&comp, NULL, NULL));
}

void test_prefab_cmp_name_apply_adds_name_and_ignores_empty(void)
{
    ecs_entity_t named = ecs_create();
    pf_component_name_t good = {.name = "entity_name"};
    pf_component_name_ops()->apply(named, &good);
    int idx = ent_index_checked(named);
    TEST_ASSERT_TRUE((ecs_mask[idx] & CMP_MASK(CMP_NAME)) != 0);
    TEST_ASSERT_EQUAL_STRING("entity_name", cmp_name[idx].name);

    ecs_entity_t empty = ecs_create();
    pf_component_name_t bad = {.name = ""};
    pf_component_name_ops()->apply(empty, &bad);
    int empty_idx = ent_index_checked(empty);
    TEST_ASSERT_FALSE((ecs_mask[empty_idx] & CMP_MASK(CMP_NAME)) != 0);
}
