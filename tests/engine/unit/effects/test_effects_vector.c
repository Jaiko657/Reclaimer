#include "unity.h"

#include "engine/services/effects/effects.h"
#include "engine/services/effects/effects_internal.h"

#include <stddef.h>

void test_fx_vector_clears_and_counts(void)
{
    fx_lines_clear();
    fx_circles_clear();
    fx_arcs_clear();
    TEST_ASSERT_EQUAL_size_t(0, fx_line_count());
    TEST_ASSERT_EQUAL_size_t(0, fx_circle_count());
    TEST_ASSERT_EQUAL_size_t(0, fx_arc_count());
}

void test_fx_vector_push_and_read_back(void)
{
    fx_lines_clear();
    gfx_vec2 a = { 1.0f, 2.0f };
    gfx_vec2 b = { 3.0f, 4.0f };
    gfx_color c = { 0.1f, 0.2f, 0.3f, 0.4f };
    TEST_ASSERT_TRUE(fx_line_push(a, b, 5.0f, c));
    TEST_ASSERT_EQUAL_size_t(1, fx_line_count());
    const fx_line_t* ln = fx_line_at(0);
    TEST_ASSERT_NOT_NULL(ln);
    TEST_ASSERT_EQUAL_FLOAT(a.x, ln->a.x);
    TEST_ASSERT_EQUAL_FLOAT(b.y, ln->b.y);
    TEST_ASSERT_EQUAL_FLOAT(5.0f, ln->width);

    fx_circles_clear();
    gfx_vec2 ctr = { 10.0f, 20.0f };
    gfx_color c2 = { 1.0f, 0.0f, 0.0f, 1.0f };
    TEST_ASSERT_TRUE(fx_circle_push(ctr, 7.0f, 2.0f, c2, true));
    const fx_circle_t* ci = fx_circle_at(0);
    TEST_ASSERT_NOT_NULL(ci);
    TEST_ASSERT_TRUE(ci->filled);
    TEST_ASSERT_EQUAL_FLOAT(7.0f, ci->radius);

    fx_arcs_clear();
    TEST_ASSERT_TRUE(fx_arc_push(ctr, 3.0f, 0.0f, 1.57f, 1.0f, c2));
    const fx_arc_t* ar = fx_arc_at(0);
    TEST_ASSERT_NOT_NULL(ar);
    TEST_ASSERT_EQUAL_FLOAT(1.57f, ar->end_angle);
}

void test_fx_vector_at_out_of_range(void)
{
    fx_lines_clear();
    TEST_ASSERT_NULL(fx_line_at(0));
    fx_circles_clear();
    TEST_ASSERT_NULL(fx_circle_at(0));
    fx_arcs_clear();
    TEST_ASSERT_NULL(fx_arc_at(0));
}

void test_fx_vector_max_capacity(void)
{
    fx_lines_clear();
    gfx_vec2 z = { 0.0f, 0.0f };
    gfx_color black = { 0.0f, 0.0f, 0.0f, 1.0f };
    for (int i = 0; i < FX_MAX_LINES; ++i) {
        TEST_ASSERT_TRUE(fx_line_push(z, z, 1.0f, black));
    }
    TEST_ASSERT_FALSE(fx_line_push(z, z, 1.0f, black));

    fx_circles_clear();
    for (int i = 0; i < FX_MAX_CIRCLES; ++i) {
        TEST_ASSERT_TRUE(fx_circle_push(z, 1.0f, 1.0f, black, false));
    }
    TEST_ASSERT_FALSE(fx_circle_push(z, 1.0f, 1.0f, black, false));

    fx_arcs_clear();
    for (int i = 0; i < FX_MAX_ARCS; ++i) {
        TEST_ASSERT_TRUE(fx_arc_push(z, 1.0f, 0.0f, 1.0f, 1.0f, black));
    }
    TEST_ASSERT_FALSE(fx_arc_push(z, 1.0f, 0.0f, 1.0f, 1.0f, black));
}
