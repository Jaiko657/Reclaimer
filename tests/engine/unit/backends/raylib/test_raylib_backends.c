#include "unity.h"

#include "engine/core/input/input.h"
#include "engine/core/time/time.h"
#include "engine/core/backend/backend_init.h"
#include "raylib.h"

#include <stdarg.h>

bool input_backend_key_to_raylib_code(input_key key, int* out_code);

void raylib_backend_stub_reset(void);
void raylib_stub_reset(void);
void raylib_backend_stub_set_time(double t);
void raylib_backend_stub_set_frame_dt(float dt);
void raylib_backend_stub_set_fps(int fps);
typedef void (*TraceLogCallback)(int logLevel, const char* text, va_list args);
TraceLogCallback raylib_backend_stub_trace_callback(void);

void setUp(void)
{
    raylib_backend_stub_reset();
    raylib_stub_reset();
}

void tearDown(void) {}

void test_raylib_backend_init_registers_trace_callback(void)
{
    TEST_ASSERT_NULL(raylib_backend_stub_trace_callback());
    init_backend();
    TEST_ASSERT_NOT_NULL(raylib_backend_stub_trace_callback());
}

void test_raylib_time_backend_passthrough(void)
{
    raylib_backend_stub_set_time(42.5);
    raylib_backend_stub_set_frame_dt(0.016f);
    raylib_backend_stub_set_fps(62);

    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 42.5f, (float)time_now());
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.016f, time_frame_dt());
    TEST_ASSERT_EQUAL_INT(62, time_fps());
}

void test_raylib_input_tables_map_known_codes(void)
{
    int code = 0;
    TEST_ASSERT_TRUE(input_backend_key_to_raylib_code(INPUT_KEY_A, &code));
    TEST_ASSERT_EQUAL_INT(KEY_A, code);

    TEST_ASSERT_TRUE(input_backend_key_to_raylib_code(INPUT_KEY_MOUSE_LEFT_BUTTON, &code));
    TEST_ASSERT_EQUAL_INT(MOUSE_LEFT_BUTTON, code);
}

void test_raylib_input_tables_reject_invalid_codes(void)
{
    int code = -123;
    TEST_ASSERT_FALSE(input_backend_key_to_raylib_code(INPUT_KEY_INVALID, &code));
    TEST_ASSERT_FALSE(input_backend_key_to_raylib_code(INPUT_KEY_COUNT, &code));
    TEST_ASSERT_FALSE(input_backend_key_to_raylib_code(INPUT_KEY_A, NULL));
}
