#include "unity.h"

#include "engine/prefab/components/pf_components_engine.h"

static void assert_basic_ops(const pf_component_ops_t* ops, ecs_component_t expected_id, size_t expected_size)
{
    TEST_ASSERT_NOT_NULL(ops);
    TEST_ASSERT_EQUAL_INT((int)expected_id, (int)ops->id);
    TEST_ASSERT_EQUAL_UINT32((uint32_t)expected_size, (uint32_t)ops->component_size);
    TEST_ASSERT_NOT_NULL(ops->build);
    TEST_ASSERT_NOT_NULL(ops->apply);
}

void test_prefab_cmp_ops_engine_components_are_wired(void)
{
    assert_basic_ops(pf_component_pos_ops(), CMP_POS, sizeof(pf_component_pos_t));
    assert_basic_ops(pf_component_vel_ops(), CMP_VEL, sizeof(pf_component_vel_t));
    assert_basic_ops(pf_component_phys_body_ops(), CMP_PHYS_BODY, sizeof(pf_component_phys_body_t));
    assert_basic_ops(pf_component_spr_ops(), CMP_SPR, sizeof(pf_component_spr_t));
    assert_basic_ops(pf_component_anim_ops(), CMP_ANIM, sizeof(pf_component_anim_t));
    assert_basic_ops(pf_component_col_ops(), CMP_COL, sizeof(pf_component_col_t));
    assert_basic_ops(pf_component_trigger_ops(), CMP_TRIGGER, sizeof(pf_component_trigger_t));
    assert_basic_ops(pf_component_billboard_ops(), CMP_BILLBOARD, sizeof(pf_component_billboard_t));
    assert_basic_ops(pf_component_name_ops(), CMP_NAME, sizeof(pf_component_name_t));
}
