#include "unity.h"

#include "engine/services/name_entity_map/name_entity_map_internal.h"
#include "engine/ecs/core/ecs_engine_components.h"

#include <string.h>

static void reset_ecs(void)
{
    memset(ecs_mask, 0, sizeof(ecs_mask));
    memset(ecs_gen, 0, sizeof(ecs_gen));
    memset(cmp_name, 0, sizeof(cmp_name));
    CMP_NAME = 0;
}

void setUp(void)
{
    reset_ecs();
    name_entity_map_init();
}

void tearDown(void)
{
    name_entity_map_shutdown();
}

void test_name_map_bind_get_unbind_roundtrip(void)
{
    ecs_gen[3] = 1;
    ecs_entity_t e = {3u, 1u};

    TEST_ASSERT_TRUE(name_entity_map_bind("player", e));

    ecs_entity_t out = ecs_null();
    TEST_ASSERT_TRUE(name_entity_map_get("player", &out));
    TEST_ASSERT_EQUAL_UINT32(e.idx, out.idx);
    TEST_ASSERT_EQUAL_UINT32(e.gen, out.gen);

    TEST_ASSERT_TRUE(name_entity_map_unbind("player", e));
    TEST_ASSERT_FALSE(name_entity_map_get("player", &out));
}

void test_name_map_rejects_duplicate_live_binding(void)
{
    ecs_gen[2] = 1;
    ecs_gen[4] = 1;
    ecs_entity_t a = {2u, 1u};
    ecs_entity_t b = {4u, 1u};

    TEST_ASSERT_TRUE(name_entity_map_bind("same", a));
    TEST_ASSERT_FALSE(name_entity_map_bind("same", b));
}

void test_name_map_get_cleans_stale_binding(void)
{
    ecs_gen[5] = 7;
    ecs_entity_t e = {5u, 7u};
    TEST_ASSERT_TRUE(name_entity_map_bind("stale", e));

    ecs_gen[5] = 0; // entity is dead now

    ecs_entity_t out = ecs_null();
    TEST_ASSERT_FALSE(name_entity_map_get("stale", &out));
}

void test_name_map_on_add_component_binds_name(void)
{
    ecs_gen[1] = 2;
    ecs_mask[1] = CMP_MASK(CMP_NAME);
    strcpy(cmp_name[1].name, "door_a");

    name_entity_map_on_add_component(1);

    ecs_entity_t out = ecs_null();
    TEST_ASSERT_TRUE(name_entity_map_get("door_a", &out));
    TEST_ASSERT_EQUAL_UINT32(1u, out.idx);
    TEST_ASSERT_EQUAL_UINT32(2u, out.gen);
}

void test_name_map_on_destroy_entity_unbinds_name(void)
{
    ecs_gen[6] = 3;
    ecs_mask[6] = CMP_MASK(CMP_NAME);
    strcpy(cmp_name[6].name, "crate_6");
    name_entity_map_on_add_component(6);
    TEST_ASSERT_TRUE(name_entity_map_get("crate_6", NULL));

    name_entity_map_on_destroy_entity(6);
    TEST_ASSERT_FALSE(name_entity_map_get("crate_6", NULL));
}
