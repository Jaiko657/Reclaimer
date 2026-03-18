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

void test_prefab_cmp_billboard_build_parses_text_and_state(void)
{
    prefab_kv_t props[] = {
        { .name = "text", .value = "hi" },
        { .name = "state", .value = "inactive" },
        { .name = "y_offset", .value = "3" },
        { .name = "linger", .value = "4" },
    };
    prefab_component_t comp = make_comp("BILLBOARD", props, 4);

    pf_component_billboard_t out = {0};
    TEST_ASSERT_TRUE(pf_component_billboard_build(&comp, NULL, &out));
    TEST_ASSERT_EQUAL_STRING("hi", out.text);
    TEST_ASSERT_EQUAL_INT(BILLBOARD_INACTIVE, (int)out.state);
    TEST_ASSERT_EQUAL_FLOAT(3.0f, out.y_offset);
    TEST_ASSERT_EQUAL_FLOAT(4.0f, out.linger);
}

void test_prefab_cmp_billboard_build_handles_hidden_and_unknown_state(void)
{
    prefab_kv_t hidden_props[] = {
        { .name = "state", .value = "hidden" },
    };
    prefab_component_t hidden_comp = make_comp("BILLBOARD", hidden_props, 1);
    pf_component_billboard_t out = {0};
    TEST_ASSERT_TRUE(pf_component_billboard_build(&hidden_comp, NULL, &out));
    TEST_ASSERT_EQUAL_INT(BILLBOARD_INACTIVE, (int)out.state);

    prefab_kv_t unknown_props[] = {
        { .name = "state", .value = "unknown" },
    };
    prefab_component_t unknown_comp = make_comp("BILLBOARD", unknown_props, 1);
    out = (pf_component_billboard_t){0};
    TEST_ASSERT_TRUE(pf_component_billboard_build(&unknown_comp, NULL, &out));
    TEST_ASSERT_EQUAL_INT(BILLBOARD_ACTIVE, (int)out.state);
}

void test_prefab_cmp_billboard_build_rejects_null_output(void)
{
    prefab_component_t comp = make_comp("BILLBOARD", NULL, 0);
    TEST_ASSERT_FALSE(pf_component_billboard_build(&comp, NULL, NULL));
}

void test_prefab_cmp_billboard_apply_sets_component(void)
{
    ecs_entity_t e = ecs_create();
    pf_component_billboard_t bb = {
        .text = "hello",
        .y_offset = 2.0f,
        .linger = 3.0f,
        .state = BILLBOARD_ACTIVE,
    };
    pf_component_billboard_ops()->apply(e, &bb);
    int idx = ent_index_checked(e);
    TEST_ASSERT_TRUE((ecs_mask[idx] & CMP_MASK(CMP_BILLBOARD)) != 0);
    TEST_ASSERT_EQUAL_STRING("hello", cmp_billboard[idx].text);
}
