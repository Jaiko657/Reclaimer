#include "unity.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "engine/core/logger/logger.h"

typedef struct {
    int calls;
    log_level_t lvl;
    char cat[32];
    char msg[256];
} sink_state_t;

static sink_state_t g_sink;

static void test_sink(log_level_t lvl, const log_cat_t* cat, const char* fmt, va_list ap)
{
    g_sink.calls++;
    g_sink.lvl = lvl;
    snprintf(g_sink.cat, sizeof(g_sink.cat), "%s", (cat && cat->name) ? cat->name : "");
    vsnprintf(g_sink.msg, sizeof(g_sink.msg), fmt, ap);
}

void setUp(void)
{
    memset(&g_sink, 0, sizeof(g_sink));
    log_set_sink(test_sink);
    log_set_min_level(LOG_LVL_TRACE);
    log_clear_category_filters();
}

void tearDown(void)
{
}

void test_logger_min_level_gate(void)
{
    log_set_min_level(LOG_LVL_WARN);

    TEST_ASSERT_FALSE(log_would_log(LOG_LVL_INFO));
    TEST_ASSERT_TRUE(log_would_log(LOG_LVL_WARN));
    TEST_ASSERT_TRUE(log_would_log(LOG_LVL_FATAL));
}

void test_logger_message_goes_to_sink(void)
{
    log_msg(LOG_LVL_INFO, &LOGCAT_ECS, "x=%d y=%s", 3, "hi");

    TEST_ASSERT_EQUAL_INT(1, g_sink.calls);
    TEST_ASSERT_EQUAL_INT(LOG_LVL_INFO, g_sink.lvl);
    TEST_ASSERT_EQUAL_STRING("ECS", g_sink.cat);
    TEST_ASSERT_EQUAL_STRING("x=3 y=hi", g_sink.msg);
}

void test_logger_null_category_is_ok(void)
{
    log_msg(LOG_LVL_WARN, NULL, "no-cat");

    TEST_ASSERT_EQUAL_INT(1, g_sink.calls);
    TEST_ASSERT_EQUAL_INT(LOG_LVL_WARN, g_sink.lvl);
    TEST_ASSERT_EQUAL_STRING("", g_sink.cat);
    TEST_ASSERT_EQUAL_STRING("no-cat", g_sink.msg);
}

void test_logger_default_sink_path_does_not_crash(void)
{
    log_set_sink(NULL);

    log_msg(LOG_LVL_INFO, &LOGCAT_MAIN, "default sink %d", 1);

    log_cat_t anon = {0};
    log_msg(LOG_LVL_INFO, &anon, "anon cat");
}

void test_logger_log_msg_respects_min_level(void)
{
    log_set_min_level(LOG_LVL_ERROR);

    log_msg(LOG_LVL_WARN, &LOGCAT_MAIN, "should be filtered");
    TEST_ASSERT_EQUAL_INT(0, g_sink.calls);

    log_msg(LOG_LVL_ERROR, &LOGCAT_MAIN, "should pass");
    TEST_ASSERT_EQUAL_INT(1, g_sink.calls);
    TEST_ASSERT_EQUAL_STRING("should pass", g_sink.msg);
}

void test_logger_category_allow_blocks_non_matching_and_uncategorized(void)
{
    TEST_ASSERT_TRUE(log_set_category_allow_csv("ECS, AI"));

    log_msg(LOG_LVL_INFO, &LOGCAT_ECS, "ecs ok");
    TEST_ASSERT_EQUAL_INT(1, g_sink.calls);

    log_msg(LOG_LVL_INFO, &LOGCAT_MAIN, "main blocked");
    TEST_ASSERT_EQUAL_INT(1, g_sink.calls);

    log_msg(LOG_LVL_INFO, NULL, "no cat blocked");
    TEST_ASSERT_EQUAL_INT(1, g_sink.calls);
}

void test_logger_category_deny_overrides_allow_and_is_case_insensitive(void)
{
    TEST_ASSERT_TRUE(log_set_category_allow_csv("AI,ECS"));
    TEST_ASSERT_TRUE(log_set_category_deny_csv("ai"));

    log_msg(LOG_LVL_INFO, &LOGCAT_AI, "ai blocked");
    TEST_ASSERT_EQUAL_INT(0, g_sink.calls);

    log_msg(LOG_LVL_INFO, &LOGCAT_ECS, "ecs allowed");
    TEST_ASSERT_EQUAL_INT(1, g_sink.calls);
    TEST_ASSERT_EQUAL_STRING("ecs allowed", g_sink.msg);
}

void test_logger_category_csv_trim_and_dedupe(void)
{
    char out[128] = {0};
    TEST_ASSERT_TRUE(log_set_category_allow_csv("  ECS  , AI, ecs ,  "));
    log_get_category_allow_csv(out, sizeof(out));
    TEST_ASSERT_EQUAL_STRING("ECS,AI", out);
}
