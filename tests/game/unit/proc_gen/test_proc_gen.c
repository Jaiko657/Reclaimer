#include "unity.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "game/services/procedural_generation/config_factory.h"
#include "game/services/procedural_generation/dungeon.h"
#include "game/services/procedural_generation/lib/rng.h"
#include "game/services/procedural_generation/pipeline.h"

void setUp(void) {}
void tearDown(void) {}

/* FNV-1a 64-bit. Returns a hex string the test owns; caller must free. */
static char *hash_long_string(const char *data, size_t len)
{
    uint64_t h = 1469598103934665603ULL;
    for (size_t i = 0; i < len; ++i) {
        h ^= (uint64_t)(unsigned char)data[i];
        h *= 1099511628211ULL;
    }
    char *out = (char *)malloc(17);
    if (!out) return NULL;
    snprintf(out, 17, "%016lx", (unsigned long)h);
    return out;
}

static bool generate_tmx_for_seed_str(int level, const char *seed_str,
                                      char **out_tmx, size_t *out_len)
{
    DungeonConfig cfg = config_factory_config_for_level(level);
    cfg.seed = hash_string_to_seed(seed_str);

    PipelineResult result;
    GenerateStatus status = pipeline_generate_tmx(&cfg, seed_str, &result);
    if (status != GENERATE_STATUS_SUCCESS || !result.tmx) {
        pipeline_result_free(&result);
        return false;
    }

    *out_tmx = (char *)malloc(result.tmx_len + 1);
    if (!*out_tmx) {
        pipeline_result_free(&result);
        return false;
    }
    memcpy(*out_tmx, result.tmx, result.tmx_len);
    (*out_tmx)[result.tmx_len] = '\0';
    *out_len = result.tmx_len;

    pipeline_result_free(&result);
    return true;
}

void test_proc_gen_level1_seed_matthew_is_deterministic(void)
{
    char *tmx_a = NULL;
    char *tmx_b = NULL;
    size_t len_a = 0;
    size_t len_b = 0;

    TEST_ASSERT_TRUE_MESSAGE(
        generate_tmx_for_seed_str(1, "matthew", &tmx_a, &len_a),
        "first generation failed");
    TEST_ASSERT_TRUE_MESSAGE(
        generate_tmx_for_seed_str(1, "matthew", &tmx_b, &len_b),
        "second generation failed");

    char *hash_a = hash_long_string(tmx_a, len_a);
    char *hash_b = hash_long_string(tmx_b, len_b);

    TEST_ASSERT_NOT_NULL(hash_a);
    TEST_ASSERT_NOT_NULL(hash_b);
    TEST_ASSERT_EQUAL_STRING_MESSAGE(
        hash_a, hash_b,
        "level 1 generation with seed 'matthew' is not deterministic");

    free(hash_a);
    free(hash_b);
    free(tmx_a);
    free(tmx_b);
}

void test_proc_gen_level20_seed_ecoreclaimer_is_deterministic(void)
{
    char *tmx_a = NULL;
    char *tmx_b = NULL;
    size_t len_a = 0;
    size_t len_b = 0;

    TEST_ASSERT_TRUE_MESSAGE(
        generate_tmx_for_seed_str(20, "EcoReclaimer", &tmx_a, &len_a),
        "first generation failed");
    TEST_ASSERT_TRUE_MESSAGE(
        generate_tmx_for_seed_str(20, "EcoReclaimer", &tmx_b, &len_b),
        "second generation failed");

    char *hash_a = hash_long_string(tmx_a, len_a);
    char *hash_b = hash_long_string(tmx_b, len_b);

    TEST_ASSERT_NOT_NULL(hash_a);
    TEST_ASSERT_NOT_NULL(hash_b);
    TEST_ASSERT_EQUAL_STRING_MESSAGE(
        hash_a, hash_b,
        "level 20 generation with seed 'EcoReclaimer' is not deterministic");

    free(hash_a);
    free(hash_b);
    free(tmx_a);
    free(tmx_b);
}

void test_proc_gen_different_seeds_produce_different_maps(void)
{
    char *tmx_a = NULL;
    char *tmx_b = NULL;
    size_t len_a = 0;
    size_t len_b = 0;

    TEST_ASSERT_TRUE_MESSAGE(
        generate_tmx_for_seed_str(1, "matthew", &tmx_a, &len_a),
        "first generation failed");
    TEST_ASSERT_TRUE_MESSAGE(
        generate_tmx_for_seed_str(1, "EcoReclaimer", &tmx_b, &len_b),
        "second generation failed");

    char *hash_a = hash_long_string(tmx_a, len_a);
    char *hash_b = hash_long_string(tmx_b, len_b);

    TEST_ASSERT_NOT_NULL(hash_a);
    TEST_ASSERT_NOT_NULL(hash_b);
    TEST_ASSERT_FALSE_MESSAGE(
        strcmp(hash_a, hash_b) == 0,
        "level 1 with seeds 'matthew' and 'EcoReclaimer' produced identical maps");

    free(hash_a);
    free(hash_b);
    free(tmx_a);
    free(tmx_b);
}

void test_proc_gen_same_seed_different_levels_produce_different_maps(void)
{
    char *tmx_a = NULL;
    char *tmx_b = NULL;
    size_t len_a = 0;
    size_t len_b = 0;

    TEST_ASSERT_TRUE_MESSAGE(
        generate_tmx_for_seed_str(1, "matthew", &tmx_a, &len_a),
        "level 1 generation failed");
    TEST_ASSERT_TRUE_MESSAGE(
        generate_tmx_for_seed_str(20, "matthew", &tmx_b, &len_b),
        "level 20 generation failed");

    char *hash_a = hash_long_string(tmx_a, len_a);
    char *hash_b = hash_long_string(tmx_b, len_b);

    TEST_ASSERT_NOT_NULL(hash_a);
    TEST_ASSERT_NOT_NULL(hash_b);
    TEST_ASSERT_FALSE_MESSAGE(
        strcmp(hash_a, hash_b) == 0,
        "seed 'matthew' produced identical maps for level 1 and level 20");

    free(hash_a);
    free(hash_b);
    free(tmx_a);
    free(tmx_b);
}

void test_proc_gen_empty_seed_is_deterministic(void)
{
    char *tmx_a = NULL;
    char *tmx_b = NULL;
    size_t len_a = 0;
    size_t len_b = 0;

    TEST_ASSERT_TRUE_MESSAGE(
        generate_tmx_for_seed_str(1, "", &tmx_a, &len_a),
        "first generation with empty seed failed");
    TEST_ASSERT_TRUE_MESSAGE(
        generate_tmx_for_seed_str(1, "", &tmx_b, &len_b),
        "second generation with empty seed failed");

    char *hash_a = hash_long_string(tmx_a, len_a);
    char *hash_b = hash_long_string(tmx_b, len_b);

    TEST_ASSERT_NOT_NULL(hash_a);
    TEST_ASSERT_NOT_NULL(hash_b);
    TEST_ASSERT_EQUAL_STRING_MESSAGE(
        hash_a, hash_b,
        "level 1 generation with empty seed is not deterministic");

    free(hash_a);
    free(hash_b);
    free(tmx_a);
    free(tmx_b);
}

