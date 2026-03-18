#include "unity.h"

#include "engine/services/room_entity_map/room_entity_map.h"
#include "engine/ecs/core/ecs_core.h"
#include "engine/ecs/ecs_engine.h"
#include "engine/ecs/core/ecs_engine_components.h"
#include "room_entity_map_stubs.h"

#include <string.h>

static void reset_ecs(void)
{
    memset(ecs_mask, 0, sizeof(ecs_mask));
    memset(ecs_gen, 0, sizeof(ecs_gen));
    memset(cmp_pos, 0, sizeof(cmp_pos));
    CMP_POS = 0;
}

void room_entity_map_rebuild(void);

void setUp(void)
{
    reset_ecs();
    room_entity_map_stub_reset_world();
    room_entity_map_init();
}

void tearDown(void)
{
    room_entity_map_shutdown();
}

void test_room_entity_map_returns_null_when_not_valid(void)
{
    room_entity_map_rebuild();
    TEST_ASSERT_NULL(room_entity_map_get(0));
}

void test_room_entity_map_adds_entity_for_room_point(void)
{
    room_entity_map_stub_set_ready(2);
    room_entity_map_stub_set_room_lookup(WORLD_AREAS_POINT_IN_ROOM, 1);

    ecs_gen[10] = 1;
    ecs_mask[10] = CMP_MASK(CMP_POS);
    cmp_pos[10].x = 12.0f;
    cmp_pos[10].y = 3.0f;

    room_entity_map_rebuild();

    const room_entity_list_t* list = room_entity_map_get(1);
    TEST_ASSERT_NOT_NULL(list);
    TEST_ASSERT_EQUAL_INT(1, list->count);
    TEST_ASSERT_EQUAL_INT(10, list->entity_idx[0]);
}

void test_room_entity_map_adds_entity_to_both_door_rooms(void)
{
    room_entity_map_stub_set_ready(4);
    room_entity_map_stub_set_door(1, 2);

    ecs_gen[7] = 1;
    ecs_mask[7] = CMP_MASK(CMP_POS);
    cmp_pos[7].x = 4.0f;
    cmp_pos[7].y = 8.0f;

    room_entity_map_rebuild();

    const room_entity_list_t* a = room_entity_map_get(1);
    const room_entity_list_t* b = room_entity_map_get(2);
    TEST_ASSERT_NOT_NULL(a);
    TEST_ASSERT_NOT_NULL(b);
    TEST_ASSERT_EQUAL_INT(1, a->count);
    TEST_ASSERT_EQUAL_INT(1, b->count);
    TEST_ASSERT_EQUAL_INT(7, a->entity_idx[0]);
    TEST_ASSERT_EQUAL_INT(7, b->entity_idx[0]);
}
