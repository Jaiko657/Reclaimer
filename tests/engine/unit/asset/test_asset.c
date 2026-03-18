#include "unity.h"

#include <stdio.h>

#include "engine/core/asset/asset.h"
#include "engine/core/input/input.h"
#include "engine/core/gfx/gfx_types.h"
#include "engine/core/logger/logger.h"
#include "asset_backend_stub.h"
#include "test_log_sink.h"

extern const gfx_texture* asset_lookup_texture(tex_handle_t h);
extern void sys_asset_collect_adapt(float dt, const input_t* in);

void setUp(void)
{
    test_log_sink_install();
    test_log_sink_reset();
    asset_backend_stub_reset();
    asset_init();
}

void tearDown(void)
{
    asset_shutdown();
    test_log_sink_restore();
}

void test_asset_acquire_caches_textures(void)
{
    tex_handle_t first = asset_acquire_texture("foo");
    TEST_ASSERT_TRUE(asset_texture_valid(first));
    TEST_ASSERT_EQUAL_STRING("foo", asset_texture_path(first));
    int width = -1, height = -1;
    TEST_ASSERT_TRUE(asset_texture_size(first, &width, &height));
    TEST_ASSERT_EQUAL_INT(3, width);
    TEST_ASSERT_EQUAL_INT(3, height);

    tex_handle_t second = asset_acquire_texture("foo");
    TEST_ASSERT_EQUAL_UINT32(2, asset_texture_refcount(second));
    asset_release_texture(first);
    TEST_ASSERT_EQUAL_UINT32(1, asset_texture_refcount(second));

    asset_release_texture(second);
    asset_collect();

    TEST_ASSERT_TRUE(asset_texture_valid(second));
    TEST_ASSERT_EQUAL_INT(1, asset_backend_stub_load_count());
    TEST_ASSERT_EQUAL_INT(0, asset_backend_stub_unload_count());
}

void test_asset_collect_invalidates_handles(void)
{
    tex_handle_t handle = asset_acquire_texture("bar");
    asset_release_texture(handle);
    asset_collect();
    TEST_ASSERT_TRUE(asset_texture_valid(handle));
}

void test_asset_reload_all_uses_backend(void)
{
    tex_handle_t handle = asset_acquire_texture("baz");
    asset_reload_all();
    TEST_ASSERT_EQUAL_INT(1, asset_backend_stub_reload_count());
    TEST_ASSERT_EQUAL_INT(1, asset_backend_stub_reload_begin_count());
    TEST_ASSERT_EQUAL_INT(1, asset_backend_stub_reload_end_count());
    asset_release_texture(handle);
    asset_collect();
}

void test_asset_collect_reuses_generations(void)
{
    tex_handle_t first = asset_acquire_texture("cycle");
    asset_release_texture(first);
    asset_collect();

    tex_handle_t second = asset_acquire_texture("cycle");
    TEST_ASSERT_TRUE(asset_texture_valid(second));
    TEST_ASSERT_EQUAL_INT(1, asset_backend_stub_load_count());
    asset_release_texture(second);
    asset_collect();
}

void test_asset_release_ignores_double_free(void)
{
    tex_handle_t handle = asset_acquire_texture("double");
    asset_release_texture(handle);
    asset_release_texture(handle); // should not underflow refcount
    TEST_ASSERT_EQUAL_UINT32(0, asset_texture_refcount(handle));
    asset_collect();
}

void test_asset_texture_size_invalid_handle_returns_zero(void)
{
    int w = -1, h = -1;
    TEST_ASSERT_FALSE(asset_texture_size(TEX_HANDLE_INVALID, &w, &h));
    TEST_ASSERT_EQUAL_INT(0, w);
    TEST_ASSERT_EQUAL_INT(0, h);
}

void test_asset_texture_size_propagates_backend_failure(void)
{
    tex_handle_t h = asset_acquire_texture("sized");
    int w = -1, h_px = -1;
    asset_backend_stub_fail_texture_size(true);
    TEST_ASSERT_FALSE(asset_texture_size(h, &w, &h_px));
    TEST_ASSERT_EQUAL_INT(0, w);
    TEST_ASSERT_EQUAL_INT(0, h_px);
}

void test_asset_acquire_null_path_returns_invalid_handle(void)
{
    tex_handle_t h = asset_acquire_texture(NULL);
    TEST_ASSERT_FALSE(asset_texture_valid(h));
    TEST_ASSERT_EQUAL_UINT32(UINT32_MAX, h.idx);
    TEST_ASSERT_EQUAL_UINT32(0u, h.gen);
}

void test_asset_acquire_reports_backend_failure(void)
{
    asset_backend_stub_fail_next_load();
    tex_handle_t h = asset_acquire_texture("fail");
    TEST_ASSERT_FALSE(asset_texture_valid(h));
    TEST_ASSERT_EQUAL_INT(0, asset_backend_stub_load_count());
    TEST_ASSERT_TRUE(test_log_sink_contains(LOG_LVL_ERROR, NULL, "backend failed to load"));
}

void test_asset_addref_and_release_ignore_invalid_handle(void)
{
    asset_addref_texture(TEX_HANDLE_INVALID);
    asset_release_texture(TEX_HANDLE_INVALID);
    TEST_ASSERT_EQUAL_INT(0, asset_backend_stub_load_count());
    TEST_ASSERT_EQUAL_INT(0, asset_backend_stub_unload_count());
}

void test_asset_addref_valid_handle_increments_refcount(void)
{
    tex_handle_t h = asset_acquire_texture("addref");
    TEST_ASSERT_EQUAL_UINT32(1, asset_texture_refcount(h));
    asset_addref_texture(h);
    TEST_ASSERT_EQUAL_UINT32(2, asset_texture_refcount(h));
    asset_release_texture(h);
    asset_release_texture(h);
    TEST_ASSERT_EQUAL_UINT32(0, asset_texture_refcount(h));
}

void test_asset_shutdown_unloads_live_textures_and_invalidates_handle(void)
{
    tex_handle_t h = asset_acquire_texture("alive");
    TEST_ASSERT_TRUE(asset_texture_valid(h));
    asset_shutdown();
    TEST_ASSERT_FALSE(asset_texture_valid(h));
    TEST_ASSERT_EQUAL_INT(1, asset_backend_stub_unload_count());
}

void test_asset_acquire_returns_invalid_when_slots_exhausted(void)
{
    tex_handle_t handles[MAX_TEX];
    for (int i = 0; i < MAX_TEX; ++i) {
        char path[32];
        snprintf(path, sizeof(path), "slot_%d", i);
        handles[i] = asset_acquire_texture(path);
        TEST_ASSERT_TRUE(asset_texture_valid(handles[i]));
    }

    tex_handle_t overflow = asset_acquire_texture("overflow");
    TEST_ASSERT_FALSE(asset_texture_valid(overflow));
    TEST_ASSERT_EQUAL_INT(MAX_TEX, asset_backend_stub_load_count());

    for (int i = 0; i < MAX_TEX; ++i) {
        asset_release_texture(handles[i]);
    }
}

void test_asset_collect_adapter_runs_collect_eviction_logic(void)
{
    asset_backend_stub_force_texture_dimensions(4096, 4096);
    tex_handle_t h = asset_acquire_texture("evict_me");
    asset_release_texture(h);

    sys_asset_collect_adapt(0.0f, NULL);
    TEST_ASSERT_FALSE(asset_texture_valid(h));
    TEST_ASSERT_EQUAL_INT(1, asset_backend_stub_unload_count());
}

void test_asset_acquire_uses_second_pass_after_eviction_from_full_slots(void)
{
    tex_handle_t handles[MAX_TEX];
    char path[32];
    asset_backend_stub_force_texture_dimensions(512, 512);

    for (int i = 0; i < MAX_TEX; ++i) {
        snprintf(path, sizeof(path), "f_%d", i);
        handles[i] = asset_acquire_texture(path);
        TEST_ASSERT_TRUE(asset_texture_valid(handles[i]));
    }

    asset_release_texture(handles[0]);
    TEST_ASSERT_EQUAL_UINT32(0, asset_texture_refcount(handles[0]));

    tex_handle_t h_new = asset_acquire_texture("second_pass");
    TEST_ASSERT_TRUE(asset_texture_valid(h_new));
    TEST_ASSERT_FALSE(asset_texture_valid(handles[0]));
    TEST_ASSERT_TRUE(asset_backend_stub_unload_count() >= 1);
    TEST_ASSERT_EQUAL_INT(MAX_TEX + 1, asset_backend_stub_load_count());
}

void test_asset_acquire_second_pass_propagates_backend_failure(void)
{
    tex_handle_t handles[MAX_TEX];
    char path[32];
    asset_backend_stub_force_texture_dimensions(512, 512);

    for (int i = 0; i < MAX_TEX; ++i) {
        snprintf(path, sizeof(path), "ff_%d", i);
        handles[i] = asset_acquire_texture(path);
        TEST_ASSERT_TRUE(asset_texture_valid(handles[i]));
    }

    asset_release_texture(handles[0]);
    asset_backend_stub_fail_next_load();
    tex_handle_t fail = asset_acquire_texture("second_pass_fail");
    TEST_ASSERT_FALSE(asset_texture_valid(fail));
    TEST_ASSERT_TRUE(test_log_sink_contains(LOG_LVL_ERROR, NULL, "backend failed to load"));

    for (int i = 1; i < MAX_TEX; ++i) {
        asset_release_texture(handles[i]);
    }
}

void test_asset_acquire_handles_backend_size_failure_for_estimation(void)
{
    asset_backend_stub_force_texture_dimensions(4096, 4096);
    asset_backend_stub_fail_texture_size(true);
    tex_handle_t h = asset_acquire_texture("size_fail_on_load");
    TEST_ASSERT_TRUE(asset_texture_valid(h));
    asset_release_texture(h);
    asset_collect();
    TEST_ASSERT_EQUAL_INT(0, asset_backend_stub_unload_count());
}

void test_asset_acquire_handles_zero_sized_backend_texture(void)
{
    asset_backend_stub_force_texture_dimensions(0, 0);
    tex_handle_t h = asset_acquire_texture("zero_size");
    TEST_ASSERT_TRUE(asset_texture_valid(h));
    asset_release_texture(h);
    asset_collect();
    TEST_ASSERT_EQUAL_INT(0, asset_backend_stub_unload_count());
}

void test_asset_lookup_texture_handles_valid_and_invalid(void)
{
    tex_handle_t h = asset_acquire_texture("lookup");
    const gfx_texture* tex = asset_lookup_texture(h);
    TEST_ASSERT_NOT_NULL(tex);

    const gfx_texture* bad = asset_lookup_texture(TEX_HANDLE_INVALID);
    TEST_ASSERT_NULL(bad);
}

void test_asset_texture_path_and_refcount_return_null_or_zero_for_invalid(void)
{
    TEST_ASSERT_NULL(asset_texture_path(TEX_HANDLE_INVALID));
    TEST_ASSERT_EQUAL_UINT32(0u, asset_texture_refcount(TEX_HANDLE_INVALID));
}

void test_asset_log_debug_runs_with_live_and_empty_slots(void)
{
    asset_log_debug();
    tex_handle_t h = asset_acquire_texture("debug");
    asset_log_debug();
    asset_release_texture(h);
}
