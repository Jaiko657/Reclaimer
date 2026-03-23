#include "unity.h"

#include <stddef.h>

#include "engine/prefab/components/pf_components_engine.h"
#include "engine/ecs/ecs.h"
#include "engine/ecs/core/ecs_core.h"
#include "game/ecs/ecs_game.h"

static prefab_component_t make_anim_comp(const char* xml, prefab_kv_t* props, size_t prop_count)
{
    return (prefab_component_t){
        .id = ECS_MAX_COMPONENTS,
        .type_name = (char*)"ANIM",
        .xml = (char*)xml,
        .props = props,
        .prop_count = prop_count,
        .override_after_spawn = false,
    };
}

void test_prefab_cmp_anim_build_flattens_sequences(void)
{
    const char* xml =
        "<component>"
        "  <anim name=\"walk\">"
        "    <frame col=\"0\" row=\"0\"/>"
        "    <frame col=\"1\" row=\"0\"/>"
        "  </anim>"
        "  <anim name=\"idle\">"
        "    <frame col=\"2\" row=\"1\"/>"
        "  </anim>"
        "</component>";
    prefab_kv_t props[] = {
        { .name = "frame_w", .value = "16" },
        { .name = "frame_h", .value = "17" },
        { .name = "fps", .value = "6.0" },
    };
    prefab_component_t comp = make_anim_comp(xml, props, 3);

    pf_component_anim_t out = {0};
    TEST_ASSERT_TRUE(pf_component_anim_build(&comp, NULL, &out));
    TEST_ASSERT_EQUAL_INT(16, out.frame_w);
    TEST_ASSERT_EQUAL_INT(17, out.frame_h);
    TEST_ASSERT_EQUAL_FLOAT(6.0f, out.fps);
    TEST_ASSERT_EQUAL_INT(2, out.anim_count);
    TEST_ASSERT_EQUAL_INT(2, out.frame_buffer_width);
    TEST_ASSERT_EQUAL_INT(2, out.frame_buffer_height);
    TEST_ASSERT_EQUAL_INT(2, out.frames_per_anim[0]);
    TEST_ASSERT_EQUAL_INT(1, out.frames_per_anim[1]);
    TEST_ASSERT_TRUE(out.loops_per_anim[0]);
    TEST_ASSERT_TRUE(out.loops_per_anim[1]);
    const anim_frame_coord_t* walk_00 = pf_component_anim_frame_coord(&out, 0, 0);
    const anim_frame_coord_t* walk_01 = pf_component_anim_frame_coord(&out, 0, 1);
    const anim_frame_coord_t* idle_00 = pf_component_anim_frame_coord(&out, 1, 0);
    TEST_ASSERT_NOT_NULL(walk_00);
    TEST_ASSERT_NOT_NULL(walk_01);
    TEST_ASSERT_NOT_NULL(idle_00);
    TEST_ASSERT_EQUAL_INT(0, walk_00->col);
    TEST_ASSERT_EQUAL_INT(0, walk_00->row);
    TEST_ASSERT_EQUAL_INT(1, walk_01->col);
    TEST_ASSERT_EQUAL_INT(0, walk_01->row);
    TEST_ASSERT_EQUAL_INT(2, idle_00->col);
    TEST_ASSERT_EQUAL_INT(1, idle_00->row);
    TEST_ASSERT_EQUAL_STRING("walk", out.anim_names[0]);
    TEST_ASSERT_EQUAL_STRING("idle", out.anim_names[1]);
    pf_component_anim_free(&out);
}

void test_prefab_cmp_anim_build_reads_loop_attribute(void)
{
    const char* xml =
        "<component>"
        "  <anim name=\"wake\" loop=\"false\">"
        "    <frame col=\"0\" row=\"0\"/>"
        "    <frame col=\"1\" row=\"0\"/>"
        "  </anim>"
        "  <anim name=\"scan\">"
        "    <frame col=\"2\" row=\"0\"/>"
        "  </anim>"
        "</component>";
    prefab_kv_t props[] = {
        { .name = "frame_w", .value = "16" },
        { .name = "frame_h", .value = "16" },
        { .name = "fps", .value = "8.0" },
    };
    prefab_component_t comp = make_anim_comp(xml, props, 3);

    pf_component_anim_t out = {0};
    TEST_ASSERT_TRUE(pf_component_anim_build(&comp, NULL, &out));
    TEST_ASSERT_FALSE(out.loops_per_anim[0]);
    TEST_ASSERT_TRUE(out.loops_per_anim[1]);
    pf_component_anim_free(&out);
}

void test_prefab_cmp_anim_build_handles_empty_anim_list(void)
{
    prefab_component_t comp = make_anim_comp("<component></component>", NULL, 0);
    pf_component_anim_t out = {0};
    TEST_ASSERT_TRUE(pf_component_anim_build(&comp, NULL, &out));
    TEST_ASSERT_EQUAL_INT(0, out.anim_count);
    TEST_ASSERT_EQUAL_INT(0, out.frame_buffer_width);
    TEST_ASSERT_NULL(out.frames_per_anim);
    TEST_ASSERT_NULL(out.loops_per_anim);
    TEST_ASSERT_NULL(out.frames);
    pf_component_anim_free(&out);
}

void test_prefab_cmp_anim_build_rejects_missing_or_invalid_xml(void)
{
    prefab_component_t missing_xml = make_anim_comp(NULL, NULL, 0);
    pf_component_anim_t out = {0};
    TEST_ASSERT_FALSE(pf_component_anim_build(&missing_xml, NULL, &out));

    prefab_component_t invalid_xml = make_anim_comp("<notcomponent/>", NULL, 0);
    TEST_ASSERT_FALSE(pf_component_anim_build(&invalid_xml, NULL, &out));

    prefab_component_t malformed_xml = make_anim_comp("<component", NULL, 0);
    TEST_ASSERT_FALSE(pf_component_anim_build(&malformed_xml, NULL, &out));
}

void test_prefab_cmp_anim_frame_helpers_validate_bounds(void)
{
    pf_component_anim_t anim = {0};
    TEST_ASSERT_FALSE(pf_component_anim_frame_coord_valid(&anim, 0, 0));
    TEST_ASSERT_NULL(pf_component_anim_frame_coord(&anim, 0, 0));
    TEST_ASSERT_NULL(pf_component_anim_frame_coord_mut(&anim, 0, 0));
}

void test_prefab_cmp_anim_build_rejects_null_out(void)
{
    prefab_component_t comp = make_anim_comp("<component/>", NULL, 0);
    TEST_ASSERT_FALSE(pf_component_anim_build(&comp, NULL, NULL));
}

void test_prefab_cmp_anim_apply_sets_component_mask(void)
{
    const char* xml =
        "<component>"
        "  <anim name=\"idle\">"
        "    <frame col=\"0\" row=\"0\"/>"
        "  </anim>"
        "</component>";
    prefab_component_t comp = make_anim_comp(xml, NULL, 0);
    pf_component_anim_t out = {0};
    TEST_ASSERT_TRUE(pf_component_anim_build(&comp, NULL, &out));

    ecs_entity_t e = ecs_create();
    pf_component_anim_ops()->apply(e, &out);
    int idx = ent_index_checked(e);
    TEST_ASSERT_TRUE((ecs_mask[idx] & CMP_MASK(CMP_ANIM)) != 0);
    pf_component_anim_ops()->free(&out);
}
