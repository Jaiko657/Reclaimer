#include "unity.h"

#include <string.h>

#include "engine/debug/debug_str/debug_str_registry.h"
#include "debug_str_stubs.h"

static bool stub_formatter(ecs_entity_t e, char* out, size_t cap)
{
    (void)e;
    if (!out || cap == 0) return false;
    const char* text = "stub-ok";
    if (strlen(text) + 1 > cap) return false;
    memcpy(out, text, strlen(text) + 1);
    return true;
}

void setUp(void)
{
    debug_str_stub_reset();
}

void tearDown(void)
{
}

void test_debug_str_registry_starts_empty(void)
{
    char out[32] = {0};
    const ecs_entity_t alive = { .idx = 0, .gen = 1 };
    TEST_ASSERT_FALSE(debug_str_component((ecs_component_t)63, alive, out, sizeof(out)));
}

void test_debug_str_register_custom_formatter_then_query_component(void)
{
    char out[32] = {0};
    const ecs_component_t custom_id = (ecs_component_t)61;
    const ecs_entity_t alive = { .idx = 2, .gen = 1 };

    TEST_ASSERT_TRUE(debug_str_register(custom_id, stub_formatter));
    TEST_ASSERT_TRUE(debug_str_component(custom_id, alive, out, sizeof(out)));
    TEST_ASSERT_EQUAL_STRING("stub-ok", out);
}

void test_debug_str_component_rejects_dead_entity(void)
{
    char out[16] = {0};
    const ecs_component_t custom_id = (ecs_component_t)62;
    const ecs_entity_t dead = { .idx = 5, .gen = 0 };

    TEST_ASSERT_TRUE(debug_str_register(custom_id, stub_formatter));
    TEST_ASSERT_FALSE(debug_str_component(custom_id, dead, out, sizeof(out)));
}
