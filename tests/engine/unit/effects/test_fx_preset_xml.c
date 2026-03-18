#define _GNU_SOURCE
#include "unity.h"

#include "engine/services/effects/fx_preset_xml.h"
#include "engine/services/effects/fx_anim_library.h"
#include "engine/services/effects/effects.h"
#include "engine/services/effects/effects_internal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define FIXTURE_DIR "tests/engine/unit/effects/fixtures"

static void drain_all(void)
{
    while (fx_sprite_anim_count() > 0) {
        fx_sprite_anims_tick(100.0f);
    }
}

static void path_join(char* out, size_t cap, const char* name)
{
    int n = snprintf(out, cap, "%s/%s", FIXTURE_DIR, name);
    TEST_ASSERT_TRUE(n > 0 && (size_t)n < cap);
}

static void write_text_file_or_fail(const char* path, const char* text)
{
    FILE* f = fopen(path, "wb");
    TEST_ASSERT_NOT_NULL(f);
    TEST_ASSERT_TRUE(fputs(text, f) >= 0);
    TEST_ASSERT_EQUAL_INT(0, fclose(f));
}

void test_fx_preset_xml_load_valid_single(void)
{
    char path[256];
    path_join(path, sizeof(path), "valid_single.xml");

    fx_anim_library_init();
    TEST_ASSERT_TRUE(fx_preset_xml_load_and_register(path));
    TEST_ASSERT_TRUE(fx_anim_library_has("hit_spark"));
    fx_anim_library_shutdown();
    drain_all();
}

void test_fx_preset_xml_load_valid_group(void)
{
    char path[256];
    path_join(path, sizeof(path), "valid_group.xml");

    fx_anim_library_init();
    TEST_ASSERT_TRUE(fx_preset_xml_load_and_register(path));
    TEST_ASSERT_TRUE(fx_anim_library_has("dust_puff"));
    fx_anim_library_shutdown();
    drain_all();
}

void test_fx_preset_xml_group_uses_name_attr(void)
{
    char path[256];
    path_join(path, sizeof(path), "valid_group_name_attr.xml");

    fx_anim_library_init();
    TEST_ASSERT_TRUE(fx_preset_xml_load_and_register(path));
    TEST_ASSERT_TRUE(fx_anim_library_has("puff_named"));
    fx_anim_library_shutdown();
    drain_all();
}

void test_fx_preset_xml_rejects_bad_root(void)
{
    char path[256];
    path_join(path, sizeof(path), "bad_root.xml");

    fx_anim_library_init();
    TEST_ASSERT_FALSE(fx_preset_xml_load_and_register(path));
    fx_anim_library_shutdown();
    drain_all();
}

void test_fx_preset_xml_rejects_single_missing_id(void)
{
    char path[256];
    path_join(path, sizeof(path), "single_missing_id.xml");

    fx_anim_library_init();
    TEST_ASSERT_FALSE(fx_preset_xml_load_and_register(path));
    fx_anim_library_shutdown();
    drain_all();
}

void test_fx_preset_xml_rejects_bad_frame(void)
{
    char path[256];
    path_join(path, sizeof(path), "bad_frame_w.xml");

    fx_anim_library_init();
    TEST_ASSERT_FALSE(fx_preset_xml_load_and_register(path));
    fx_anim_library_shutdown();
    drain_all();
}

void test_fx_preset_xml_rejects_group_without_variations(void)
{
    char path[256];
    path_join(path, sizeof(path), "group_no_variations.xml");

    fx_anim_library_init();
    TEST_ASSERT_FALSE(fx_preset_xml_load_and_register(path));
    fx_anim_library_shutdown();
    drain_all();
}

void test_fx_preset_xml_rejects_missing_file(void)
{
    fx_anim_library_init();
    TEST_ASSERT_FALSE(fx_preset_xml_load_and_register("/no/such/file_ecore_fx.xml"));
    fx_anim_library_shutdown();
    drain_all();
}

void test_fx_preset_xml_rejects_empty_path(void)
{
    fx_anim_library_init();
    TEST_ASSERT_FALSE(fx_preset_xml_load_and_register(NULL));
    TEST_ASSERT_FALSE(fx_preset_xml_load_and_register(""));
    fx_anim_library_shutdown();
    drain_all();
}

void test_fx_preset_xml_utf8_bom_and_pi_stripped(void)
{
    char tpl[] = "/tmp/ecore_fx_bom_XXXXXX";
    int fd = mkstemp(tpl);
    TEST_ASSERT_TRUE(fd >= 0);

    FILE* f = fdopen(fd, "wb");
    TEST_ASSERT_NOT_NULL(f);
    unsigned char bom[] = { 0xEF, 0xBB, 0xBF };
    TEST_ASSERT_EQUAL_size_t(3, fwrite(bom, 1, 3, f));
    const char* body = "<?xml version=\"1.0\"?><fx_sprite_anim id=\"bom_id\" texture=\"bt.png\" "
                       "frame_w=\"8\" frame_h=\"8\" frame_count=\"1\" fps=\"5\"/>";
    TEST_ASSERT_TRUE(fputs(body, f) >= 0);
    TEST_ASSERT_EQUAL_INT(0, fclose(f));

    fx_anim_library_init();
    TEST_ASSERT_TRUE(fx_preset_xml_load_and_register(tpl));
    TEST_ASSERT_TRUE(fx_anim_library_has("bom_id"));
    fx_anim_library_shutdown();
    drain_all();

    remove(tpl);
}

void test_fx_preset_xml_rejects_bad_optional_int_attr(void)
{
    char tpl[] = "/tmp/ecore_fx_bad_opt_int_XXXXXX";
    int fd = mkstemp(tpl);
    TEST_ASSERT_TRUE(fd >= 0);
    close(fd);
    write_text_file_or_fail(
        tpl,
        "<fx_sprite_anim id=\"opt_int\" texture=\"t.png\" frame_w=\"8\" frame_h=\"8\" "
        "frame_count=\"1\" fps=\"6\" start_col=\"oops\"/>"
    );

    fx_anim_library_init();
    TEST_ASSERT_FALSE(fx_preset_xml_load_and_register(tpl));
    fx_anim_library_shutdown();
    drain_all();
    remove(tpl);
}

void test_fx_preset_xml_rejects_missing_required_texture(void)
{
    char tpl[] = "/tmp/ecore_fx_missing_texture_XXXXXX";
    int fd = mkstemp(tpl);
    TEST_ASSERT_TRUE(fd >= 0);
    close(fd);
    write_text_file_or_fail(
        tpl,
        "<fx_sprite_anim id=\"no_tex\" frame_w=\"8\" frame_h=\"8\" frame_count=\"1\" fps=\"6\"/>"
    );

    fx_anim_library_init();
    TEST_ASSERT_FALSE(fx_preset_xml_load_and_register(tpl));
    fx_anim_library_shutdown();
    drain_all();
    remove(tpl);
}

void test_fx_preset_xml_rejects_group_without_id_or_name(void)
{
    char tpl[] = "/tmp/ecore_fx_group_noname_XXXXXX";
    int fd = mkstemp(tpl);
    TEST_ASSERT_TRUE(fd >= 0);
    close(fd);
    write_text_file_or_fail(
        tpl,
        "<fx_sprite_anim_group>"
        "  <variation weight=\"1\" texture=\"t.png\" frame_w=\"8\" frame_h=\"8\" frame_count=\"1\" fps=\"6\"/>"
        "</fx_sprite_anim_group>"
    );

    fx_anim_library_init();
    TEST_ASSERT_FALSE(fx_preset_xml_load_and_register(tpl));
    fx_anim_library_shutdown();
    drain_all();
    remove(tpl);
}

void test_fx_preset_xml_rejects_group_bad_variation_weight(void)
{
    char tpl[] = "/tmp/ecore_fx_group_bad_weight_XXXXXX";
    int fd = mkstemp(tpl);
    TEST_ASSERT_TRUE(fd >= 0);
    close(fd);
    write_text_file_or_fail(
        tpl,
        "<fx_sprite_anim_group id=\"g_bad_weight\">"
        "  <variation weight=\"0\" texture=\"t.png\" frame_w=\"8\" frame_h=\"8\" frame_count=\"1\" fps=\"6\"/>"
        "</fx_sprite_anim_group>"
    );

    fx_anim_library_init();
    TEST_ASSERT_FALSE(fx_preset_xml_load_and_register(tpl));
    fx_anim_library_shutdown();
    drain_all();
    remove(tpl);
}

void test_fx_preset_xml_rejects_group_bad_variation_desc(void)
{
    char tpl[] = "/tmp/ecore_fx_group_bad_desc_XXXXXX";
    int fd = mkstemp(tpl);
    TEST_ASSERT_TRUE(fd >= 0);
    close(fd);
    write_text_file_or_fail(
        tpl,
        "<fx_sprite_anim_group id=\"g_bad_desc\">"
        "  <variation weight=\"1\" texture=\"\" frame_w=\"8\" frame_h=\"8\" frame_count=\"1\" fps=\"6\"/>"
        "</fx_sprite_anim_group>"
    );

    fx_anim_library_init();
    TEST_ASSERT_FALSE(fx_preset_xml_load_and_register(tpl));
    fx_anim_library_shutdown();
    drain_all();
    remove(tpl);
}

void test_fx_preset_xml_rejects_duplicate_single_registration(void)
{
    char path[256];
    path_join(path, sizeof(path), "valid_single.xml");

    fx_anim_library_init();
    TEST_ASSERT_TRUE(fx_preset_xml_load_and_register(path));
    TEST_ASSERT_FALSE(fx_preset_xml_load_and_register(path));
    fx_anim_library_shutdown();
    drain_all();
}

void test_fx_preset_xml_rejects_duplicate_group_registration(void)
{
    char path[256];
    path_join(path, sizeof(path), "valid_group.xml");

    fx_anim_library_init();
    TEST_ASSERT_TRUE(fx_preset_xml_load_and_register(path));
    TEST_ASSERT_FALSE(fx_preset_xml_load_and_register(path));
    fx_anim_library_shutdown();
    drain_all();
}
