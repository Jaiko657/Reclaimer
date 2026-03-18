#define _GNU_SOURCE
#include "unity.h"

#include "engine/services/effects/fx_anim_library.h"
#include "engine/services/effects/effects.h"
#include "engine/services/effects/effects_internal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static void drain_all(void)
{
    while (fx_sprite_anim_count() > 0) {
        fx_sprite_anims_tick(100.0f);
    }
}

void test_fx_anim_library_init_shutdown(void)
{
    fx_anim_library_init();
    TEST_ASSERT_EQUAL_size_t(0, fx_anim_library_count());
    fx_anim_library_shutdown();
    TEST_ASSERT_EQUAL_size_t(0, fx_anim_library_count());
}

void test_fx_anim_library_register_variations_rejects_bad_args(void)
{
    fx_anim_library_init();
    fx_sprite_anim_desc_t d = { 0 };
    d.texture_path = "z.png";
    d.frame_w = 8;
    d.frame_h = 8;
    d.frame_count = 2;
    d.fps = 10.0f;
    fx_anim_library_variation_t v = { 1.0f, d };

    TEST_ASSERT_FALSE(fx_anim_library_register_variations(NULL, &v, 1));
    TEST_ASSERT_FALSE(fx_anim_library_register_variations("", &v, 1));
    TEST_ASSERT_FALSE(fx_anim_library_register_variations("id", NULL, 1));
    TEST_ASSERT_FALSE(fx_anim_library_register_variations("id", &v, 0));

    fx_anim_library_variation_t badw = v;
    badw.weight = 0.0f;
    TEST_ASSERT_FALSE(fx_anim_library_register_variations("w0", &badw, 1));

    fx_anim_library_variation_t badf = v;
    badf.desc.frame_w = 0;
    TEST_ASSERT_FALSE(fx_anim_library_register_variations("badf", &badf, 1));

    fx_anim_library_variation_t badtp = v;
    badtp.desc.use_existing_texture = false;
    badtp.desc.texture_path = NULL;
    TEST_ASSERT_FALSE(fx_anim_library_register_variations("badtp", &badtp, 1));

    TEST_ASSERT_TRUE(fx_anim_library_register_variations("ok", &v, 1));
    TEST_ASSERT_FALSE(fx_anim_library_register_variations("ok", &v, 1));

    fx_anim_library_shutdown();
    drain_all();
}

void test_fx_anim_library_register_spawn_has(void)
{
    fx_anim_library_init();
    drain_all();

    fx_sprite_anim_desc_t d = { 0 };
    d.texture_path = "lib.png";
    d.frame_w = 8;
    d.frame_h = 8;
    d.frame_count = 2;
    d.fps = 10.0f;
    TEST_ASSERT_TRUE(fx_anim_library_register("fx1", &d));
    TEST_ASSERT_TRUE(fx_anim_library_has("fx1"));
    TEST_ASSERT_EQUAL_size_t(1, fx_anim_library_count());

    TEST_ASSERT_TRUE(fx_anim_library_spawn("fx1", (gfx_vec2){ 5.0f, 6.0f }));
    TEST_ASSERT_EQUAL_size_t(1, fx_sprite_anim_count());
    const fx_sprite_anim_t* s = fx_sprite_anim_at(0);
    TEST_ASSERT_NOT_NULL(s);
    TEST_ASSERT_EQUAL_FLOAT(5.0f, s->dst.x);
    TEST_ASSERT_EQUAL_FLOAT(6.0f, s->dst.y);

    drain_all();
    TEST_ASSERT_FALSE(fx_anim_library_spawn("missing", (gfx_vec2){ 0, 0 }));

    fx_anim_library_shutdown();
    drain_all();
}

void test_fx_anim_library_weighted_variations(void)
{
    fx_anim_library_init();
    drain_all();

    fx_sprite_anim_desc_t da = { 0 };
    da.texture_path = "wa.png";
    da.frame_w = 11;
    da.frame_h = 8;
    da.frame_count = 2;
    da.fps = 10.0f;
    fx_sprite_anim_desc_t db = da;
    db.texture_path = "wb.png";
    db.frame_w = 22;

    fx_anim_library_variation_t vars[2] = {
        { 1.0f, da },
        { 1.0f, db },
    };
    TEST_ASSERT_TRUE(fx_anim_library_register_variations("dual", vars, 2));

    bool seen11 = false;
    bool seen22 = false;
    for (int i = 0; i < 500; ++i) {
        TEST_ASSERT_TRUE(fx_anim_library_spawn("dual", (gfx_vec2){ 0.0f, 0.0f }));
        const fx_sprite_anim_t* s = fx_sprite_anim_at(0);
        TEST_ASSERT_NOT_NULL(s);
        if (s->frame_w == 11) seen11 = true;
        if (s->frame_w == 22) seen22 = true;
        drain_all();
    }
    TEST_ASSERT_TRUE(seen11);
    TEST_ASSERT_TRUE(seen22);

    fx_anim_library_shutdown();
    drain_all();
}

void test_fx_anim_library_register_null_template(void)
{
    fx_anim_library_init();
    TEST_ASSERT_FALSE(fx_anim_library_register("nope", NULL));
    fx_anim_library_shutdown();
}

void test_fx_anim_library_load_presets_dir_bad_path(void)
{
    fx_anim_library_init();
    TEST_ASSERT_FALSE(fx_anim_library_load_presets_dir(NULL));
    TEST_ASSERT_FALSE(fx_anim_library_load_presets_dir(""));
    TEST_ASSERT_FALSE(fx_anim_library_load_presets_dir("/nonexistent_dir_ecore_fx_zzzz"));
    fx_anim_library_shutdown();
}

void test_fx_anim_library_load_presets_dir_temp(void)
{
    char dir[] = "/tmp/ecore_fx_presets_XXXXXX";
    TEST_ASSERT_NOT_NULL(mkdtemp(dir));

    char path[512];
    int n = snprintf(path, sizeof(path),
        "%s/one.xml", dir);
    TEST_ASSERT_TRUE(n > 0 && (size_t)n < sizeof(path));

    FILE* f = fopen(path, "w");
    TEST_ASSERT_NOT_NULL(f);
    fprintf(f,
        "<?xml version=\"1.0\"?><fx_sprite_anim id=\"from_dir\" texture=\"td.png\" "
        "frame_w=\"8\" frame_h=\"8\" frame_count=\"1\" fps=\"5\"/>");
    TEST_ASSERT_EQUAL_INT(0, fclose(f));

    fx_anim_library_init();
    TEST_ASSERT_TRUE(fx_anim_library_load_presets_dir(dir));
    TEST_ASSERT_TRUE(fx_anim_library_has("from_dir"));

    fx_anim_library_shutdown();
    drain_all();

    remove(path);
    remove(dir);
}
