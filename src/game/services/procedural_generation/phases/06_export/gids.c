// Phase 06 / gids — serialise the two tile layers on a Dungeon into
// Tiled-compatible CSV strings. Worst-case sizing: each gid fits in ~5
// digits plus a comma, so `len * 8` bytes is plenty.

#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#include "internal.h"

int export_build_csv_layers(const Dungeon *d,
                            char **out_bg_csv, size_t *out_bg_len,
                            char **out_wall_csv, size_t *out_wall_len) {
    *out_bg_csv = NULL;
    *out_wall_csv = NULL;
    *out_bg_len = 0;
    *out_wall_len = 0;

    if (!d || !d->tiled_background || !d->tiled_walls) return -1;
    int len = d->grid.width * d->grid.height;

    size_t csv_cap = (size_t)len * 8;
    char *bgCsv = (char *)malloc(csv_cap);
    char *wallCsv = (char *)malloc(csv_cap);
    if (!bgCsv || !wallCsv) {
        free(bgCsv); free(wallCsv);
        return -1;
    }
    bgCsv[0] = '\0';
    wallCsv[0] = '\0';

    size_t bgLen = 0, wallLen = 0;
    for (int i = 0; i < len; ++i) {
        int gidB = d->tiled_background[i];
        int gidW = d->tiled_walls[i];
        char buf[32];
        int n = snprintf(buf, sizeof(buf), "%d", gidB);
        if (bgLen + (size_t)n + 2 > csv_cap) break;
        memcpy(bgCsv + bgLen, buf, (size_t)n);
        bgLen += (size_t)n;
        if (i != len - 1) bgCsv[bgLen++] = ',';

        n = snprintf(buf, sizeof(buf), "%d", gidW);
        if (wallLen + (size_t)n + 2 > csv_cap) break;
        memcpy(wallCsv + wallLen, buf, (size_t)n);
        wallLen += (size_t)n;
        if (i != len - 1) wallCsv[wallLen++] = ',';
    }
    bgCsv[bgLen] = '\0';
    wallCsv[wallLen] = '\0';

    *out_bg_csv = bgCsv;
    *out_wall_csv = wallCsv;
    *out_bg_len = bgLen;
    *out_wall_len = wallLen;
    return 0;
}
