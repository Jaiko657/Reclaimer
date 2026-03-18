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

void test_prefab_cmp_phys_body_build_parses_type_and_mass(void)
{
    prefab_kv_t props[] = {
        { .name = "type", .value = "static" },
        { .name = "mass", .value = "2.5" },
    };
    prefab_component_t comp = make_comp("PHYS_BODY", props, 2);

    pf_component_phys_body_t out = {0};
    TEST_ASSERT_TRUE(pf_component_phys_body_build(&comp, NULL, &out));
    TEST_ASSERT_EQUAL_INT(PHYS_STATIC, (int)out.type);
    TEST_ASSERT_EQUAL_FLOAT(2.5f, out.mass);
}

void test_prefab_cmp_phys_body_build_supports_numeric_and_tag_bit_masks(void)
{
    prefab_kv_t numeric_props[] = {
        { .name = "category_bits", .value = "0x11" },
        { .name = "mask_bits", .value = "34" },
    };
    prefab_component_t numeric_comp = make_comp("PHYS_BODY", numeric_props, 2);
    pf_component_phys_body_t out = {0};
    TEST_ASSERT_TRUE(pf_component_phys_body_build(&numeric_comp, NULL, &out));
    TEST_ASSERT_EQUAL_UINT(0x11u, out.category_bits);
    TEST_ASSERT_EQUAL_UINT(34u, out.mask_bits);

    prefab_kv_t fallback_props[] = {
        { .name = "type", .value = "invalid" },
        { .name = "category_bits", .value = "bad-number" },
        { .name = "mask_bits", .value = "still-bad" },
        { .name = "category", .value = "player|pickup" },
        { .name = "mask", .value = "all" },
    };
    prefab_component_t fallback_comp = make_comp("PHYS_BODY", fallback_props, 5);
    out = (pf_component_phys_body_t){0};
    TEST_ASSERT_TRUE(pf_component_phys_body_build(&fallback_comp, NULL, &out));
    TEST_ASSERT_EQUAL_INT(PHYS_DYNAMIC, (int)out.type);
    TEST_ASSERT_NOT_EQUAL(0u, out.category_bits);
    TEST_ASSERT_NOT_EQUAL(0u, out.mask_bits);
}

void test_prefab_cmp_phys_body_build_rejects_null_output(void)
{
    prefab_component_t comp = make_comp("PHYS_BODY", NULL, 0);
    TEST_ASSERT_FALSE(pf_component_phys_body_build(&comp, NULL, NULL));
}

void test_prefab_cmp_phys_body_apply_sets_component(void)
{
    ecs_entity_t e = ecs_create();
    pf_component_phys_body_t body = {
        .type = PHYS_KINEMATIC,
        .mass = 4.0f,
        .category_bits = 0x2u,
        .mask_bits = 0x3u,
    };
    pf_component_phys_body_ops()->apply(e, &body);
    int idx = ent_index_checked(e);
    TEST_ASSERT_TRUE((ecs_mask[idx] & CMP_MASK(CMP_PHYS_BODY)) != 0);
    TEST_ASSERT_EQUAL_INT(PHYS_KINEMATIC, (int)cmp_phys_body[idx].type);
}
