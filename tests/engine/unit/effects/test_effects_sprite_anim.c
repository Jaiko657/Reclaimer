#include "unity.h"

#include "effects_stubs.h"

#include "engine/services/effects/effects.h"
#include "engine/services/effects/effects_internal.h"

static void drain_sprite_anims(void)
{
    while (fx_sprite_anim_count() > 0) {
        fx_sprite_anims_tick(10.0f);
    }
}

void test_fx_sprite_anim_spawn_validation(void)
{
    drain_sprite_anims();
    effects_test_asset_release_count_reset();

    TEST_ASSERT_FALSE(fx_sprite_anim_spawn(NULL));

    fx_sprite_anim_desc_t d = { 0 };
    d.texture_path = "x.png";
    d.frame_w = 0;
    d.frame_h = 8;
    d.frame_count = 4;
    d.fps = 10.0f;
    TEST_ASSERT_FALSE(fx_sprite_anim_spawn(&d));

    d.frame_w = 8;
    d.frame_h = 8;
    d.frame_count = 0;
    TEST_ASSERT_FALSE(fx_sprite_anim_spawn(&d));

    d.frame_count = 4;
    d.fps = 0.0f;
    TEST_ASSERT_FALSE(fx_sprite_anim_spawn(&d));

    d.fps = 10.0f;
    d.use_existing_texture = false;
    d.texture_path = NULL;
    TEST_ASSERT_FALSE(fx_sprite_anim_spawn(&d));

    d.texture_path = "ok.png";
    d.use_existing_texture = true;
    d.texture = (tex_handle_t){ 0, 0 };
    TEST_ASSERT_FALSE(fx_sprite_anim_spawn(&d));

    drain_sprite_anims();
}

void test_fx_sprite_anim_spawn_and_tick_strip(void)
{
    drain_sprite_anims();
    effects_test_asset_release_count_reset();

    fx_sprite_anim_desc_t d = { 0 };
    d.texture_path = "strip.png";
    d.frame_w = 16;
    d.frame_h = 24;
    d.start_col = 2;
    d.start_row = 1;
    d.frame_count = 5;
    d.fps = 10.0f;
    d.pos = (gfx_vec2){ 100.0f, 200.0f };
    d.origin = (gfx_vec2){ 0.5f, 0.5f };
    d.rotation_deg = 15.0f;
    d.tint = (gfx_color){ 0.5f, 0.6f, 0.7f, 0.8f };

    TEST_ASSERT_TRUE(fx_sprite_anim_spawn(&d));
    TEST_ASSERT_EQUAL_size_t(1, fx_sprite_anim_count());
    const fx_sprite_anim_t* fx = fx_sprite_anim_at(0);
    TEST_ASSERT_NOT_NULL(fx);
    TEST_ASSERT_EQUAL_FLOAT((float)(2 * 16), fx->src.x);
    TEST_ASSERT_EQUAL_FLOAT((float)(1 * 24), fx->src.y);
    TEST_ASSERT_EQUAL_FLOAT(100.0f, fx->dst.x);
    TEST_ASSERT_EQUAL_FLOAT(0.5f, fx->origin.x);
    TEST_ASSERT_EQUAL_FLOAT(15.0f, fx->rotation_deg);
    TEST_ASSERT_EQUAL_FLOAT(0.6f, fx->tint.g);

    fx_sprite_anims_tick(0.15f);
    fx = fx_sprite_anim_at(0);
    TEST_ASSERT_NOT_NULL(fx);
    int frame = (int)(0.15f * 10.0f);
    TEST_ASSERT_EQUAL_INT(1, frame);
    TEST_ASSERT_EQUAL_FLOAT((float)((2 + frame) * 16), fx->src.x);

    drain_sprite_anims();
    TEST_ASSERT_TRUE(effects_test_asset_release_count() >= 1);
}

void test_fx_sprite_anim_tick_clamps_negative_dt(void)
{
    drain_sprite_anims();
    fx_sprite_anim_desc_t d = { 0 };
    d.texture_path = "a.png";
    d.frame_w = 8;
    d.frame_h = 8;
    d.frame_count = 10;
    d.fps = 10.0f;
    TEST_ASSERT_TRUE(fx_sprite_anim_spawn(&d));
    fx_sprite_anims_tick(-1.0f);
    const fx_sprite_anim_t* fx = fx_sprite_anim_at(0);
    TEST_ASSERT_NOT_NULL(fx);
    TEST_ASSERT_EQUAL_FLOAT(0.0f, fx->age_sec);
    drain_sprite_anims();
}

void test_fx_sprite_anim_use_existing_texture(void)
{
    drain_sprite_anims();
    effects_test_asset_release_count_reset();

    fx_sprite_anim_desc_t d = { 0 };
    d.use_existing_texture = true;
    d.texture = (tex_handle_t){ 3, 1 };
    d.frame_w = 8;
    d.frame_h = 8;
    d.frame_count = 2;
    d.fps = 5.0f;
    TEST_ASSERT_TRUE(fx_sprite_anim_spawn(&d));
    drain_sprite_anims();
    TEST_ASSERT_EQUAL_INT(0, effects_test_asset_release_count());
}

void test_fx_sprite_anim_completes_and_removes(void)
{
    drain_sprite_anims();
    fx_sprite_anim_desc_t d = { 0 };
    d.texture_path = "b.png";
    d.frame_w = 8;
    d.frame_h = 8;
    d.frame_count = 3;
    d.fps = 10.0f;
    TEST_ASSERT_TRUE(fx_sprite_anim_spawn(&d));
    fx_sprite_anims_tick(1.0f);
    TEST_ASSERT_EQUAL_size_t(0, fx_sprite_anim_count());
}
