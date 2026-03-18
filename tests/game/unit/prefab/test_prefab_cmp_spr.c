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

void test_prefab_cmp_spr_build_parses_path_src_and_origin(void)
{
    prefab_kv_t props[] = {
        { .name = "path", .value = "tex.png" },
        { .name = "src", .value = "1,2,3,4" },
        { .name = "ox", .value = "5" },
        { .name = "oy", .value = "6" },
    };
    prefab_component_t comp = make_comp("SPR", props, 4);

    pf_component_spr_t out = {0};
    TEST_ASSERT_TRUE(pf_component_spr_build(&comp, NULL, &out));
    TEST_ASSERT_EQUAL_STRING("tex.png", out.path);
    TEST_ASSERT_EQUAL_FLOAT(1.0f, out.src.x);
    TEST_ASSERT_EQUAL_FLOAT(2.0f, out.src.y);
    TEST_ASSERT_EQUAL_FLOAT(3.0f, out.src.w);
    TEST_ASSERT_EQUAL_FLOAT(4.0f, out.src.h);
    TEST_ASSERT_EQUAL_FLOAT(5.0f, out.ox);
    TEST_ASSERT_EQUAL_FLOAT(6.0f, out.oy);
}

void test_prefab_cmp_spr_build_returns_false_when_missing_path(void)
{
    prefab_component_t comp = make_comp("SPR", NULL, 0);
    pf_component_spr_t out = {0};
    TEST_ASSERT_FALSE(pf_component_spr_build(&comp, NULL, &out));
}

void test_prefab_cmp_spr_build_uses_tex_fallback_and_src_component_fields(void)
{
    prefab_kv_t props[] = {
        { .name = "tex", .value = "fallback.png" },
        { .name = "src", .value = "1,2,3,4" },
        { .name = "src_x", .value = "10" },
        { .name = "src_w", .value = "30" },
        { .name = "rotation", .value = "90" },
    };
    prefab_component_t comp = make_comp("SPR", props, 5);
    pf_component_spr_t out = {0};
    TEST_ASSERT_TRUE(pf_component_spr_build(&comp, NULL, &out));
    TEST_ASSERT_EQUAL_STRING("fallback.png", out.path);
    TEST_ASSERT_EQUAL_FLOAT(10.0f, out.src.x);
    TEST_ASSERT_EQUAL_FLOAT(2.0f, out.src.y);
    TEST_ASSERT_EQUAL_FLOAT(30.0f, out.src.w);
    TEST_ASSERT_EQUAL_FLOAT(4.0f, out.src.h);
    TEST_ASSERT_EQUAL_FLOAT(90.0f, out.rotation_deg);
}

void test_prefab_cmp_spr_build_rejects_null_output(void)
{
    prefab_component_t comp = make_comp("SPR", NULL, 0);
    TEST_ASSERT_FALSE(pf_component_spr_build(&comp, NULL, NULL));
}

void test_prefab_cmp_spr_apply_sets_sprite_component(void)
{
    ecs_entity_t e = ecs_create();
    pf_component_spr_t spr = {
        .path = "sheet.png",
        .src = gfx_rect_xywh(1.0f, 2.0f, 3.0f, 4.0f),
        .ox = 5.0f,
        .oy = 6.0f,
        .rotation_deg = 7.0f,
    };
    pf_component_spr_ops()->apply(e, &spr);
    int idx = ent_index_checked(e);
    TEST_ASSERT_TRUE((ecs_mask[idx] & CMP_MASK(CMP_SPR)) != 0);
    TEST_ASSERT_EQUAL_FLOAT(1.0f, cmp_spr[idx].src.x);
    TEST_ASSERT_EQUAL_FLOAT(7.0f, cmp_spr[idx].rotation_deg);
}
