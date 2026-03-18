#include "unity.h"

#include "game/services/navigation/nav_dynamic_occupancy.h"

#include "nav_dynamic_test_stubs.h"

#include <stdint.h>
#include <string.h>

enum { kEntityCost = 100 };

static void stub_blocker(int idx, float x, float y, float hx, float hy)
{
    ecs_gen[idx] = 1u;
    ecs_mask[idx] = (ComponentMask)(CMP_MASK(CMP_POS) | CMP_MASK(CMP_COL) | CMP_MASK(CMP_PHYS_BODY));
    cmp_pos[idx].x = x;
    cmp_pos[idx].y = y;
    cmp_col[idx].hx = hx;
    cmp_col[idx].hy = hy;
    cmp_phys_body[idx].created = true;
}

void test_nav_dynamic_occ_init_reset_and_null_stats(void)
{
    nav_dynamic_test_stub_reset();

    nav_dynamic_occupancy_t occ;
    nav_dynamic_occupancy_init(&occ);
    TEST_ASSERT_EQUAL_INT(-1, occ.self_entity_idx);

    nav_dynamic_occupancy_get_last_stats(NULL);

    nav_dynamic_occupancy_stats_t st = {0};
    nav_dynamic_occupancy_get_last_stats(&st);
    TEST_ASSERT_FALSE(st.valid);

    nav_dynamic_occupancy_reset(&occ);
    nav_dynamic_occupancy_get_last_stats(&st);
    TEST_ASSERT_FALSE(st.valid);
}

void test_nav_dynamic_occ_build_rejects_null_occ(void)
{
    nav_dynamic_test_stub_reset();
    TEST_ASSERT_FALSE(nav_dynamic_occupancy_build(NULL, -1, 0, -1));
}

void test_nav_dynamic_occ_room_scoped_detects_blocker(void)
{
    nav_dynamic_test_stub_reset();

    stub_blocker(2, 16.0f, 16.0f, 4.0f, 4.0f);
    nav_dynamic_test_stub_add_room_entity(0, 2);

    nav_dynamic_occupancy_t occ;
    nav_dynamic_occupancy_init(&occ);
    TEST_ASSERT_TRUE(nav_dynamic_occupancy_build(&occ, -1, 0, -1));

    TEST_ASSERT_GREATER_THAN(0, occ.candidate_count);
    TEST_ASSERT_EQUAL_UINT8(kEntityCost, nav_dynamic_occupancy_rect_cost(&occ, 16.0f, 16.0f, 0.0f, 0.0f));

    nav_dynamic_occupancy_stats_t st;
    nav_dynamic_occupancy_get_last_stats(&st);
    TEST_ASSERT_TRUE(st.valid);

    nav_dynamic_occupancy_reset(&occ);
}

void test_nav_dynamic_occ_room_scoped_fails_when_areas_not_ready(void)
{
    nav_dynamic_test_stub_reset();
    nav_dynamic_test_stub_set_areas_ready(false);

    nav_dynamic_occupancy_t occ;
    nav_dynamic_occupancy_init(&occ);
    TEST_ASSERT_FALSE(nav_dynamic_occupancy_build(&occ, -1, 0, -1));

    nav_dynamic_occupancy_reset(&occ);
}

void test_nav_dynamic_occ_room_scoped_fails_bad_exit_room(void)
{
    nav_dynamic_test_stub_reset();

    nav_dynamic_occupancy_t occ;
    nav_dynamic_occupancy_init(&occ);
    TEST_ASSERT_FALSE(nav_dynamic_occupancy_build(&occ, -1, 0, 30));

    nav_dynamic_occupancy_reset(&occ);
}

void test_nav_dynamic_occ_global_fallback_with_full_scan(void)
{
    nav_dynamic_test_stub_reset();

    stub_blocker(3, 32.0f, 16.0f, 4.0f, 4.0f);

    nav_dynamic_occupancy_t occ;
    nav_dynamic_occupancy_init(&occ);
    TEST_ASSERT_TRUE(nav_dynamic_occupancy_build(&occ, -1, -1, -1));

    TEST_ASSERT_GREATER_THAN(0, occ.candidate_count);
    TEST_ASSERT_NOT_NULL(occ.extra_cost_subtiles);
    TEST_ASSERT_EQUAL_UINT8(kEntityCost, nav_dynamic_occupancy_rect_cost(&occ, 32.0f, 16.0f, 0.0f, 0.0f));

    nav_dynamic_occupancy_reset(&occ);
}

void test_nav_dynamic_occ_global_excludes_self(void)
{
    nav_dynamic_test_stub_reset();

    stub_blocker(4, 40.0f, 16.0f, 4.0f, 4.0f);

    nav_dynamic_occupancy_t occ;
    nav_dynamic_occupancy_init(&occ);
    TEST_ASSERT_TRUE(nav_dynamic_occupancy_build(&occ, 4, -1, -1));

    TEST_ASSERT_EQUAL_INT(0, nav_dynamic_occupancy_rect_cost(&occ, 40.0f, 16.0f, 0.0f, 0.0f));

    nav_dynamic_occupancy_reset(&occ);
}

void test_nav_dynamic_occ_excludes_player_tag(void)
{
    nav_dynamic_test_stub_reset();

    stub_blocker(5, 24.0f, 16.0f, 4.0f, 4.0f);
    ecs_mask[5] |= CMP_MASK(CMP_PLAYER);

    nav_dynamic_occupancy_t occ;
    nav_dynamic_occupancy_init(&occ);
    TEST_ASSERT_TRUE(nav_dynamic_occupancy_build(&occ, -1, 0, -1));
    TEST_ASSERT_EQUAL_INT(0, occ.blocker_count);

    nav_dynamic_occupancy_reset(&occ);
}

void test_nav_dynamic_occ_excludes_dead_entity(void)
{
    nav_dynamic_test_stub_reset();

    stub_blocker(6, 20.0f, 16.0f, 4.0f, 4.0f);
    ecs_gen[6] = 0;

    nav_dynamic_occupancy_t occ;
    nav_dynamic_occupancy_init(&occ);
    TEST_ASSERT_TRUE(nav_dynamic_occupancy_build(&occ, -1, 0, -1));
    TEST_ASSERT_EQUAL_INT(0, occ.blocker_count);

    nav_dynamic_occupancy_reset(&occ);
}

void test_nav_dynamic_occ_excludes_zero_collider(void)
{
    nav_dynamic_test_stub_reset();

    stub_blocker(7, 20.0f, 16.0f, 0.0f, 4.0f);

    nav_dynamic_occupancy_t occ;
    nav_dynamic_occupancy_init(&occ);
    TEST_ASSERT_TRUE(nav_dynamic_occupancy_build(&occ, -1, 0, -1));
    TEST_ASSERT_EQUAL_INT(0, occ.blocker_count);

    nav_dynamic_occupancy_reset(&occ);
}

void test_nav_dynamic_occ_excludes_uncreated_phys_body(void)
{
    nav_dynamic_test_stub_reset();

    stub_blocker(8, 20.0f, 16.0f, 4.0f, 4.0f);
    cmp_phys_body[8].created = false;

    nav_dynamic_occupancy_t occ;
    nav_dynamic_occupancy_init(&occ);
    TEST_ASSERT_TRUE(nav_dynamic_occupancy_build(&occ, -1, 0, -1));
    TEST_ASSERT_EQUAL_INT(0, occ.blocker_count);

    nav_dynamic_occupancy_reset(&occ);
}

void test_nav_dynamic_occ_global_fails_without_world_geometry(void)
{
    nav_dynamic_test_stub_reset();
    nav_dynamic_test_stub_set_world_tiles(0, 0, false);

    nav_dynamic_occupancy_t occ;
    nav_dynamic_occupancy_init(&occ);
    TEST_ASSERT_FALSE(nav_dynamic_occupancy_build(&occ, -1, -1, -1));

    nav_dynamic_occupancy_reset(&occ);
}

void test_nav_dynamic_occ_rect_cost_null_and_empty_occ(void)
{
    nav_dynamic_test_stub_reset();
    TEST_ASSERT_EQUAL_UINT8(0, nav_dynamic_occupancy_rect_cost(NULL, 0.0f, 0.0f, 1.0f, 1.0f));

    nav_dynamic_occupancy_t occ;
    nav_dynamic_occupancy_init(&occ);
    TEST_ASSERT_EQUAL_UINT8(0, nav_dynamic_occupancy_rect_cost(&occ, 0.0f, 0.0f, 1.0f, 1.0f));

    nav_dynamic_occupancy_reset(&occ);
}

void test_nav_dynamic_occ_self_subtracts_in_room_cache(void)
{
    nav_dynamic_test_stub_reset();

    stub_blocker(10, 28.0f, 16.0f, 4.0f, 4.0f);
    stub_blocker(11, 30.0f, 16.0f, 4.0f, 4.0f);
    nav_dynamic_test_stub_add_room_entity(0, 10);
    nav_dynamic_test_stub_add_room_entity(0, 11);

    nav_dynamic_occupancy_t occ;
    nav_dynamic_occupancy_init(&occ);
    TEST_ASSERT_TRUE(nav_dynamic_occupancy_build(&occ, 10, 0, -1));

    TEST_ASSERT_EQUAL_UINT8(kEntityCost, nav_dynamic_occupancy_rect_cost(&occ, 30.0f, 16.0f, 0.0f, 0.0f));
    TEST_ASSERT_EQUAL_UINT8(0, nav_dynamic_occupancy_rect_cost(&occ, 10.0f, 16.0f, 0.0f, 0.0f));

    nav_dynamic_occupancy_reset(&occ);
}

void test_nav_dynamic_occ_dual_room_exit_cache(void)
{
    nav_dynamic_test_stub_reset();

    stub_blocker(12, 16.0f, 16.0f, 4.0f, 4.0f);
    stub_blocker(13, 80.0f, 16.0f, 4.0f, 4.0f);
    nav_dynamic_test_stub_add_room_entity(0, 12);
    nav_dynamic_test_stub_add_room_entity(1, 13);

    nav_dynamic_occupancy_t occ;
    nav_dynamic_occupancy_init(&occ);
    TEST_ASSERT_TRUE(nav_dynamic_occupancy_build(&occ, -1, 0, 1));

    TEST_ASSERT_EQUAL_UINT8(kEntityCost, nav_dynamic_occupancy_rect_cost(&occ, 16.0f, 16.0f, 0.0f, 0.0f));
    TEST_ASSERT_EQUAL_UINT8(kEntityCost, nav_dynamic_occupancy_rect_cost(&occ, 80.0f, 16.0f, 0.0f, 0.0f));

    nav_dynamic_occupancy_reset(&occ);
}

void test_nav_dynamic_occ_world_gen_invalidates_room_cache(void)
{
    nav_dynamic_test_stub_reset();

    stub_blocker(14, 12.0f, 16.0f, 4.0f, 4.0f);
    nav_dynamic_test_stub_add_room_entity(0, 14);

    nav_dynamic_occupancy_t occ;
    nav_dynamic_occupancy_init(&occ);
    TEST_ASSERT_TRUE(nav_dynamic_occupancy_build(&occ, -1, 0, -1));
    TEST_ASSERT_GREATER_THAN(0, occ.stamped_subtiles);

    nav_dynamic_test_stub_set_world_gen(1u);
    TEST_ASSERT_TRUE(nav_dynamic_occupancy_build(&occ, -1, 0, -1));
    TEST_ASSERT_GREATER_THAN(0, occ.stamped_subtiles);

    nav_dynamic_occupancy_reset(&occ);
}

void test_nav_dynamic_occ_entity_on_door_is_scoped(void)
{
    nav_dynamic_test_stub_reset();
    nav_dynamic_test_stub_set_door_at(62.0f, 16.0f, 0, 1);

    stub_blocker(15, 62.0f, 16.0f, 2.0f, 2.0f);
    nav_dynamic_test_stub_add_room_entity(0, 15);

    nav_dynamic_occupancy_t occ;
    nav_dynamic_occupancy_init(&occ);
    TEST_ASSERT_TRUE(nav_dynamic_occupancy_build(&occ, -1, 0, 1));
    TEST_ASSERT_GREATER_THAN(0, occ.candidate_count);

    nav_dynamic_occupancy_reset(&occ);
}

void test_nav_dynamic_occ_global_rect_cost_clamps_out_of_grid(void)
{
    nav_dynamic_test_stub_reset();
    stub_blocker(16, 32.0f, 16.0f, 4.0f, 4.0f);

    nav_dynamic_occupancy_t occ;
    nav_dynamic_occupancy_init(&occ);
    TEST_ASSERT_TRUE(nav_dynamic_occupancy_build(&occ, -1, -1, -1));

    TEST_ASSERT_EQUAL_UINT8(0, nav_dynamic_occupancy_rect_cost(&occ, 10000.0f, 10000.0f, 1.0f, 1.0f));

    nav_dynamic_occupancy_reset(&occ);
}

void test_nav_dynamic_occ_room_cache_recomputes_when_entity_moves(void)
{
    nav_dynamic_test_stub_reset();

    stub_blocker(17, 24.0f, 16.0f, 4.0f, 4.0f);
    nav_dynamic_test_stub_add_room_entity(0, 17);

    nav_dynamic_occupancy_t occ;
    nav_dynamic_occupancy_init(&occ);
    TEST_ASSERT_TRUE(nav_dynamic_occupancy_build(&occ, -1, 0, -1));
    int stamped1 = occ.stamped_subtiles;

    cmp_pos[17].x = 88.0f;
    TEST_ASSERT_TRUE(nav_dynamic_occupancy_build(&occ, -1, 0, -1));
    TEST_ASSERT_NOT_EQUAL(stamped1, occ.stamped_subtiles);

    nav_dynamic_occupancy_reset(&occ);
}
