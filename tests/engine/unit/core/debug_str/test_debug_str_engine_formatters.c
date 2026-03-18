#include "unity.h"

#include <string.h>

#include "engine/debug/debug_str/debug_str_registry.h"
#include "debug_str_stubs.h"

void debug_str_register_pos(void);
void debug_str_register_col(void);
void debug_str_register_name(void);
void debug_str_register_spr(void);
void debug_str_register_trigger(void);

void test_debug_str_pos_formats_and_guards(void)
{
    char out[96] = {0};
    char short_out[8];
    const ecs_entity_t e = { .idx = 3, .gen = 1 };

    cmp_pos[3].x = 1.25f;
    cmp_pos[3].y = -7.0f;
    debug_str_register_pos();

    TEST_ASSERT_TRUE(debug_str_component(CMP_POS, e, out, sizeof(out)));
    TEST_ASSERT_EQUAL_STRING("POS(x=1.250, y=-7.000)", out);
    TEST_ASSERT_FALSE(debug_str_component(CMP_POS, e, NULL, sizeof(out)));
    TEST_ASSERT_FALSE(debug_str_component(CMP_POS, e, out, 0));

    memset(short_out, 'X', sizeof(short_out));
    TEST_ASSERT_TRUE(debug_str_component(CMP_POS, e, short_out, sizeof(short_out)));
    TEST_ASSERT_EQUAL_CHAR('\0', short_out[sizeof(short_out) - 1]);
}

void test_debug_str_col_formats_and_guards(void)
{
    char out[96] = {0};
    const ecs_entity_t e = { .idx = 4, .gen = 1 };

    cmp_col[4].hx = 2.125f;
    cmp_col[4].hy = 9.5f;
    debug_str_register_col();

    TEST_ASSERT_TRUE(debug_str_component(CMP_COL, e, out, sizeof(out)));
    TEST_ASSERT_EQUAL_STRING("COL(hx=2.12, hy=9.50)", out);
    TEST_ASSERT_FALSE(debug_str_component(CMP_COL, e, NULL, sizeof(out)));
    TEST_ASSERT_FALSE(debug_str_component(CMP_COL, e, out, 0));
}

void test_debug_str_name_formats_and_guards(void)
{
    char out[128] = {0};
    const ecs_entity_t e = { .idx = 5, .gen = 1 };

    strcpy(cmp_name[5].name, "entity_alpha");
    debug_str_register_name();

    TEST_ASSERT_TRUE(debug_str_component(CMP_NAME, e, out, sizeof(out)));
    TEST_ASSERT_EQUAL_STRING("NAME(\"entity_alpha\")", out);
    TEST_ASSERT_FALSE(debug_str_component(CMP_NAME, e, NULL, sizeof(out)));
    TEST_ASSERT_FALSE(debug_str_component(CMP_NAME, e, out, 0));
}

void test_debug_str_spr_formats_and_guards(void)
{
    char out[128] = {0};
    const ecs_entity_t e = { .idx = 6, .gen = 1 };

    cmp_spr[6].tex.idx = 9u;
    cmp_spr[6].tex.gen = 2u;
    cmp_spr[6].src = (gfx_rect){ .x = 1.0f, .y = 2.0f, .w = 16.0f, .h = 32.0f };
    debug_str_register_spr();

    TEST_ASSERT_TRUE(debug_str_component(CMP_SPR, e, out, sizeof(out)));
    TEST_ASSERT_EQUAL_STRING("SPR(tex=(9,2), src=[1.0,2.0,16.0,32.0])", out);
    TEST_ASSERT_FALSE(debug_str_component(CMP_SPR, e, NULL, sizeof(out)));
    TEST_ASSERT_FALSE(debug_str_component(CMP_SPR, e, out, 0));
}

void test_debug_str_trigger_formats_and_guards(void)
{
    char out[128] = {0};
    const ecs_entity_t e = { .idx = 7, .gen = 1 };

    cmp_trigger[7].pad = 3.5f;
    cmp_trigger[7].target_mask = 0xABCDu;
    debug_str_register_trigger();

    TEST_ASSERT_TRUE(debug_str_component(CMP_TRIGGER, e, out, sizeof(out)));
    TEST_ASSERT_EQUAL_STRING("TRIGGER(pad=3.50, target=0x000000000000ABCD)", out);
    TEST_ASSERT_FALSE(debug_str_component(CMP_TRIGGER, e, NULL, sizeof(out)));
    TEST_ASSERT_FALSE(debug_str_component(CMP_TRIGGER, e, out, 0));
}

void test_debug_str_engine_formatters_return_false_for_invalid_entity(void)
{
    char out[64] = {0};
    const ecs_entity_t e = { .idx = 1, .gen = 1 };

    debug_str_register_pos();
    debug_str_register_col();
    debug_str_register_name();
    debug_str_register_spr();
    debug_str_register_trigger();
    debug_str_stub_set_ent_index_result(-1);

    TEST_ASSERT_FALSE(debug_str_component(CMP_POS, e, out, sizeof(out)));
    TEST_ASSERT_FALSE(debug_str_component(CMP_COL, e, out, sizeof(out)));
    TEST_ASSERT_FALSE(debug_str_component(CMP_NAME, e, out, sizeof(out)));
    TEST_ASSERT_FALSE(debug_str_component(CMP_SPR, e, out, sizeof(out)));
    TEST_ASSERT_FALSE(debug_str_component(CMP_TRIGGER, e, out, sizeof(out)));
}
