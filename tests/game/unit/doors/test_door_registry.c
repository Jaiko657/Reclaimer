#include "unity.h"

#include "door_registry_test_stubs.h"
#include "game/services/doors/door_registry.h"
#include "game/ecs/ecs_game.h"

#include <string.h>

static void setup_one_door_areas(void)
{
    area_door_t d = {
        .room_a = 1,
        .room_b = 2,
        .rect_x = 90.0f,
        .rect_y = 95.0f,
        .rect_w = 20.0f,
        .rect_h = 10.0f,
    };
    door_registry_test_stub_set_doors(&d, 1);
}

void test_door_registry_init_shutdown_clears_ready(void)
{
    door_registry_test_stub_reset();
    setup_one_door_areas();
    door_registry_init();
    door_registry_rebuild_connectors();
    TEST_ASSERT_TRUE(door_registry_ready());

    door_registry_shutdown();
    TEST_ASSERT_FALSE(door_registry_ready());
    TEST_ASSERT_EQUAL(0, door_registry_count());
}

void test_door_registry_rebuild_with_null_areas_not_ready(void)
{
    door_registry_test_stub_reset();
    door_registry_test_stub_areas_return_null(true);
    door_registry_init();
    door_registry_rebuild_connectors();
    TEST_ASSERT_FALSE(door_registry_ready());
}

void test_door_registry_rebuild_zero_doors_ready_empty(void)
{
    door_registry_test_stub_reset();
    door_registry_test_stub_set_doors(NULL, 0);
    door_registry_init();
    door_registry_rebuild_connectors();
    TEST_ASSERT_TRUE(door_registry_ready());
    TEST_ASSERT_EQUAL(0, door_registry_count());
}

void test_door_registry_add_get_remove_entity(void)
{
    door_registry_test_stub_reset();
    setup_one_door_areas();
    door_registry_init();
    door_registry_rebuild_connectors();

    door_registry_test_stub_entity_set(
        4, "door_entity_1_2", 100.0f, 100.0f, false, 0 /* closed */, 500);
    ecs_entity_t e = door_registry_test_stub_entity(4);
    uint32_t gen0 = door_registry_semantic_generation();
    door_registry_add_entity(e);
    TEST_ASSERT_TRUE(gen0 <= door_registry_semantic_generation());

    door_plan_record_t rec = {0};
    TEST_ASSERT_TRUE(door_registry_get(0, &rec));
    TEST_ASSERT_EQUAL(0, rec.connector_id);
    TEST_ASSERT_EQUAL(1, (int)rec.room_a);
    TEST_ASSERT_EQUAL(2, (int)rec.room_b);
    TEST_ASSERT_EQUAL_UINT32(e.idx, rec.door_entity.idx);
    TEST_ASSERT_EQUAL_UINT32(e.gen, rec.door_entity.gen);

    door_registry_remove_entity(e);
    TEST_ASSERT_TRUE(door_registry_get(0, &rec));
    TEST_ASSERT_EQUAL_UINT32(ecs_null().idx, rec.door_entity.idx);
}

void test_door_registry_find_connector_for_entity(void)
{
    door_registry_test_stub_reset();
    setup_one_door_areas();
    door_registry_init();
    door_registry_rebuild_connectors();
    door_registry_test_stub_entity_set(2, "door_entity_1_2", 100.0f, 100.0f, false, 0, 0);
    ecs_entity_t e = door_registry_test_stub_entity(2);
    door_registry_add_entity(e);
    TEST_ASSERT_EQUAL(0, door_registry_find_connector_for_entity(e));
}

void test_door_registry_update_entity_bumps_semantic_gen_on_state_change(void)
{
    door_registry_test_stub_reset();
    setup_one_door_areas();
    door_registry_init();
    door_registry_rebuild_connectors();
    door_registry_test_stub_entity_set(2, "door_entity_1_2", 100.0f, 100.0f, false, 0, 1000);
    ecs_entity_t e = door_registry_test_stub_entity(2);
    door_registry_add_entity(e);
    uint32_t g1 = door_registry_semantic_generation();

    cmp_door[2].state = 2; /* open */
    door_registry_update_entity(e);
    uint32_t g2 = door_registry_semantic_generation();
    TEST_ASSERT_TRUE(g2 > g1);

    door_plan_record_t rec = {0};
    TEST_ASSERT_TRUE(door_registry_get(0, &rec));
    TEST_ASSERT_EQUAL(DOOR_PLAN_OPEN, rec.state);
}

void test_door_registry_locked_maps_to_plan_state(void)
{
    door_registry_test_stub_reset();
    setup_one_door_areas();
    door_registry_init();
    door_registry_rebuild_connectors();
    door_registry_test_stub_entity_set(2, "door_entity_1_2", 100.0f, 100.0f, true, 0, 0);
    ecs_entity_t e = door_registry_test_stub_entity(2);
    door_registry_add_entity(e);

    door_plan_record_t rec = {0};
    TEST_ASSERT_TRUE(door_registry_get(0, &rec));
    TEST_ASSERT_EQUAL(DOOR_PLAN_LOCKED, rec.state);
}

void test_door_registry_add_entity_ignores_bad_name(void)
{
    door_registry_test_stub_reset();
    setup_one_door_areas();
    door_registry_init();
    door_registry_rebuild_connectors();
    door_registry_test_stub_entity_set(2, "not_a_door_name", 100.0f, 100.0f, false, 0, 0);
    door_registry_add_entity(door_registry_test_stub_entity(2));

    door_plan_record_t rec = {0};
    TEST_ASSERT_TRUE(door_registry_get(0, &rec));
    TEST_ASSERT_EQUAL_UINT32(ecs_null().idx, rec.door_entity.idx);
}

void test_door_registry_add_entity_returns_when_no_door_nav_components(void)
{
    door_registry_test_stub_reset();
    setup_one_door_areas();
    door_registry_init();
    door_registry_rebuild_connectors();

    /* Alive entity but none of DOOR/NAME/POS bits set — first guard in add_entity. */
    ecs_gen[3] = 1;
    ecs_mask[3] = 0;
    strncpy(cmp_name[3].name, "door_entity_1_2", sizeof(cmp_name[3].name) - 1);
    cmp_pos[3].x = 100.0f;
    cmp_pos[3].y = 100.0f;
    door_registry_add_entity(door_registry_test_stub_entity(3));

    door_plan_record_t rec = {0};
    TEST_ASSERT_TRUE(door_registry_get(0, &rec));
    TEST_ASSERT_EQUAL_UINT32(ecs_null().idx, rec.door_entity.idx);
}

void test_door_registry_get_rejects_invalid_connector(void)
{
    door_registry_test_stub_reset();
    setup_one_door_areas();
    door_registry_init();
    door_registry_rebuild_connectors();

    door_plan_record_t rec = {0};
    TEST_ASSERT_FALSE(door_registry_get(-1, &rec));
    TEST_ASSERT_FALSE(door_registry_get(99, &rec));
}

void test_door_registry_connector_center_and_room_point(void)
{
    door_registry_test_stub_reset();
    setup_one_door_areas();
    door_registry_init();
    door_registry_rebuild_connectors();

    float cx = 0.0f, cy = 0.0f;
    TEST_ASSERT_TRUE(door_registry_connector_center(0, &cx, &cy));
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 100.0f, cx);
    TEST_ASSERT_FLOAT_WITHIN(0.01f, 100.0f, cy);

    float rx = 0.0f, ry = 0.0f;
    TEST_ASSERT_TRUE(door_registry_connector_room_point(0, 1, &rx, &ry));
    TEST_ASSERT_TRUE(door_registry_connector_room_point(0, 2, &rx, &ry));
    TEST_ASSERT_FALSE(door_registry_connector_room_point(0, 99, &rx, &ry));
}

void test_door_registry_format_connector(void)
{
    door_registry_test_stub_reset();
    setup_one_door_areas();
    door_registry_init();
    door_registry_rebuild_connectors();

    char buf[128];

    memset(buf, 'x', sizeof(buf));
    door_registry_format_connector(-3, buf, sizeof(buf));
    TEST_ASSERT_EQUAL_STRING("conn=-", buf);

    memset(buf, 0, sizeof(buf));
    door_registry_format_connector(5, buf, sizeof(buf));
    TEST_ASSERT_TRUE(strncmp(buf, "conn=5", 6) == 0);

    door_registry_test_stub_entity_set(2, "door_entity_1_2", 100.0f, 100.0f, false, 0, 0);
    ecs_entity_t e = door_registry_test_stub_entity(2);
    door_registry_add_entity(e);
    door_registry_format_connector(0, buf, sizeof(buf));
    TEST_ASSERT_TRUE(strstr(buf, "door_entity_1_2") != NULL);

    door_registry_remove_entity(e);
    door_registry_format_connector(0, buf, sizeof(buf));
    TEST_ASSERT_TRUE(strstr(buf, "rooms=1-2") != NULL);
}

void test_door_registry_plan_state_str(void)
{
    TEST_ASSERT_EQUAL_STRING("OPEN", door_registry_plan_state_str(DOOR_PLAN_OPEN));
    TEST_ASSERT_EQUAL_STRING("CLOS", door_registry_plan_state_str(DOOR_PLAN_CLOSED_OPENABLE));
    TEST_ASSERT_EQUAL_STRING("LOCK", door_registry_plan_state_str(DOOR_PLAN_LOCKED));
    TEST_ASSERT_EQUAL_STRING("BLKD", door_registry_plan_state_str(DOOR_PLAN_BLOCKED));
    TEST_ASSERT_EQUAL_STRING("?", door_registry_plan_state_str((door_plan_state_t)999));
}

void test_door_registry_rebuild_rebinds_existing_door_entities(void)
{
    door_registry_test_stub_reset();
    setup_one_door_areas();
    door_registry_init();
    door_registry_rebuild_connectors();

    door_registry_test_stub_entity_set(7, "door_entity_1_2", 100.0f, 100.0f, false, 0, 0);
    ecs_entity_t e = door_registry_test_stub_entity(7);
    door_registry_rebuild_connectors();

    door_plan_record_t rec = {0};
    TEST_ASSERT_TRUE(door_registry_get(0, &rec));
    TEST_ASSERT_EQUAL_UINT32(e.idx, rec.door_entity.idx);
}

void test_door_registry_find_connector_dead_entity_returns_minus_one(void)
{
    door_registry_test_stub_reset();
    setup_one_door_areas();
    door_registry_init();
    door_registry_rebuild_connectors();
    ecs_entity_t dead = { .idx = 3, .gen = 99 };
    TEST_ASSERT_EQUAL(-1, door_registry_find_connector_for_entity(dead));
}
