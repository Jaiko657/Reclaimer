#include "game/services/level/map_gen.h"

#include "engine/core/logger/logger.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAP_GEN_STUB_SOURCE "assets/maps/1_js.tmx"

// Usuaully works, can use command to return if it places it outside of wall
static char* map_gen_inject_return_portal(char* tmx_data)
{
    if (!tmx_data) return NULL;
    if (strstr(tmx_data, "level_return_portal")) return tmx_data;

    const char* entities = strstr(tmx_data, "name=\"entities\"");
    if (!entities) return tmx_data;

    const char* group_end = strstr(entities, "</objectgroup>");
    if (!group_end) return tmx_data;

    const char* portal =
        "  <object id=\"9000\" name=\"level_return_portal\" x=\"64\" y=\"608\" width=\"32\" height=\"32\">\n"
        "   <properties>\n"
        "    <property name=\"entityprefab\" value=\"../prefabs/level_portal_return.ent\"/>\n"
        "   </properties>\n"
        "  </object>\n";

    size_t data_len = strlen(tmx_data);
    size_t portal_len = strlen(portal);
    size_t insert_at = (size_t)(group_end - tmx_data);
    char* out = malloc(data_len + portal_len + 1);
    if (!out) {
        free(tmx_data);
        return NULL;
    }

    memcpy(out, tmx_data, insert_at);
    memcpy(out + insert_at, portal, portal_len);
    memcpy(out + insert_at + portal_len, tmx_data + insert_at, data_len - insert_at + 1);
    free(tmx_data);
    return out;
}

// TODO: Drop in my real generator, this is a testin stub effectively
char* map_gen_generate(const map_gen_params_t* params, int level_num)
{
    (void)params;
    (void)level_num;

    FILE* f = fopen(MAP_GEN_STUB_SOURCE, "rb");
    if (!f) {
        LOGC(LOGCAT_MAIN, LOG_LVL_ERROR, "map_gen: failed to open stub source %s", MAP_GEN_STUB_SOURCE);
        return NULL;
    }

    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    rewind(f);

    if (size <= 0) {
        fclose(f);
        return NULL;
    }

    char* buf = malloc((size_t)size + 1);
    if (!buf) {
        fclose(f);
        return NULL;
    }

    size_t read = fread(buf, 1, (size_t)size, f);
    fclose(f);

    buf[read] = '\0';
    return map_gen_inject_return_portal(buf);
}
