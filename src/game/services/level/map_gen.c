#include "game/services/level/map_gen.h"

#include "engine/core/logger/logger.h"

#include <stdio.h>
#include <stdlib.h>

#define LEVEL_STUB_TMX_PATH "assets/maps/level_stub_n.tmx"

static char* map_gen_load_stub_tmx(void)
{
    FILE* f = fopen(LEVEL_STUB_TMX_PATH, "rb");
    if (!f) {
        LOGC(LOGCAT_MAIN, LOG_LVL_ERROR,
             "map_gen: failed to open stub TMX %s",
             LEVEL_STUB_TMX_PATH);
        return NULL;
    }

    if (fseek(f, 0, SEEK_END) != 0) {
        fclose(f);
        LOGC(LOGCAT_MAIN, LOG_LVL_ERROR,
             "map_gen: failed to seek stub TMX %s",
             LEVEL_STUB_TMX_PATH);
        return NULL;
    }

    long size = ftell(f);
    if (size < 0) {
        fclose(f);
        LOGC(LOGCAT_MAIN, LOG_LVL_ERROR,
             "map_gen: failed to read stub TMX size %s",
             LEVEL_STUB_TMX_PATH);
        return NULL;
    }

    if (fseek(f, 0, SEEK_SET) != 0) {
        fclose(f);
        LOGC(LOGCAT_MAIN, LOG_LVL_ERROR,
             "map_gen: failed to rewind stub TMX %s",
             LEVEL_STUB_TMX_PATH);
        return NULL;
    }

    char* data = malloc((size_t)size + 1);
    if (!data) {
        fclose(f);
        LOGC(LOGCAT_MAIN, LOG_LVL_ERROR,
             "map_gen: failed to allocate %ld bytes for %s",
             size, LEVEL_STUB_TMX_PATH);
        return NULL;
    }

    size_t read_len = fread(data, 1, (size_t)size, f);
    fclose(f);
    if (read_len != (size_t)size) {
        free(data);
        LOGC(LOGCAT_MAIN, LOG_LVL_ERROR,
             "map_gen: failed to read stub TMX %s",
             LEVEL_STUB_TMX_PATH);
        return NULL;
    }

    data[size] = '\0';
    return data;
}

char* map_gen_generate(const map_gen_params_t* params)
{
    (void)params;
    return map_gen_load_stub_tmx();
}
