// Phase 06 / door_trim — build the decoration_door_trim layer that frames
// every door opening with coloured trim tiles matching the adjoining room's
// colour. Uses the BLOCKERS pattern baked in from the engine's wall->trim
// map.tmx, which tells us when a neighbour wall tile should also pick up
// trim (e.g. for corners).

#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#include "internal.h"

static int trim_base_for_color(RoomColor c) {
    switch (c) {
        case ROOM_COLOR_BLUE:   return TRIM_BASE_BLUE;
        case ROOM_COLOR_RED:    return TRIM_BASE_RED;
        case ROOM_COLOR_ORANGE: return TRIM_BASE_ORANGE;
        default:                return TRIM_BASE_BLUE;
    }
}

static int get_trim_gid(int wall_gid, RoomColor color) {
    if (wall_gid <= 0) return 0;
    int base = trim_base_for_color(color);
    return base + wall_gid;
}

static int is_door_tile(int gx, int gy, const DoorAreaRect *doors, int door_count) {
    for (int i = 0; i < door_count; ++i) {
        int dw = doors[i].w > 0 ? doors[i].w : 1;
        if (gy == doors[i].y && gx >= doors[i].x && gx < doors[i].x + dw) return 1;
    }
    return 0;
}

int export_trim_gid_at_cell(int gx, int gy, int wall_gid, RoomColor color,
                            const DoorAreaRect *doors, int door_count) {
    if (wall_gid <= 0) return 0;
    if (is_door_tile(gx, gy, doors, door_count)) return 0;
    return get_trim_gid(wall_gid, color);
}

// Unpack the BLOCKERS pattern into two O(1)-lookup bitmaps keyed by wall GID.
// BLOCKERS[i] is laid out as an 11-wide tileset slice — index → wall GID via
// `1 + 37 * (i/11) + (i%11)`.
void export_build_blocker_sets(unsigned char *left_expand, unsigned char *right_expand) {
    static const int BLOCKERS[121] = {
        0,0,851,851,851,0,850,850,850,0,0,
        0,851,0,0,0,0,0,0,0,850,0,
        0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0,
        0,851,0,0,0,0,0,0,0,850,0,
        0,851,0,0,0,0,0,0,0,850,0,
        0,0,0,0,0,0,0,0,0,0,0,
        0,0,0,0,851,0,850,0,0,0,0,
        0,0,0,0,851,0,850,0,0,0,0,
        0,0,0,0,0,0,0,0,0,0,0
    };
    memset(left_expand, 0, (size_t)MAX_WALL_GID);
    memset(right_expand, 0, (size_t)MAX_WALL_GID);
    for (int i = 0; i < 121; ++i) {
        int wall_gid = 1 + 37 * (i / 11) + (i % 11);
        if (wall_gid < MAX_WALL_GID) {
            if (BLOCKERS[i] == BLOCKER_LEFT)  left_expand[wall_gid] = 1;
            if (BLOCKERS[i] == BLOCKER_RIGHT) right_expand[wall_gid] = 1;
        }
    }
}

int *export_build_door_trim_layer(const Dungeon *d, const Areas *areas) {
    if (!d || !d->tiled_walls || !areas || !areas->room_meta || areas->door_count == 0)
        return NULL;

    int w = d->grid.width;
    int h = d->grid.height;
    int len = w * h;

    int *trim_layer = (int *)calloc((size_t)len, sizeof(int));
    if (!trim_layer) return NULL;

    unsigned char left_expand[MAX_WALL_GID], right_expand[MAX_WALL_GID];
    export_build_blocker_sets(left_expand, right_expand);

    // For each door, paint trim in the 4 adjacent cells that aren't the
    // door itself: the two "anchor" cells beside the opening always get
    // trim, and the next-out cell gets trim only if the BLOCKERS table
    // says that wall shape expands that way (so corners don't look odd).
    for (int di = 0; di < areas->door_count; ++di) {
        const DoorAreaRect *door = &areas->doors[di];
        int room_a = door->room_a;
        RoomColor color = room_a < areas->room_meta_count
            ? areas->room_meta[room_a].color : ROOM_COLOR_BLUE;
        int door_w = door->w > 0 ? door->w : 1;
        (void)h;
        int gx, gy, i;
        gy = door->y;

        gx = door->x - 1;
        if (gx >= 0 && gx < w) {
            i = gy * w + gx;
            int gid = export_trim_gid_at_cell(gx, gy, d->tiled_walls[i], color, areas->doors, areas->door_count);
            if (gid) trim_layer[i] = gid;
        }
        gx = door->x + door_w;
        if (gx < w) {
            i = gy * w + gx;
            int gid = export_trim_gid_at_cell(gx, gy, d->tiled_walls[i], color, areas->doors, areas->door_count);
            if (gid) trim_layer[i] = gid;
        }
        gx = door->x - 2;
        if (gx >= 0 && gx < w) {
            i = gy * w + gx;
            int wall_gid = d->tiled_walls[i];
            if (wall_gid > 0 && wall_gid < MAX_WALL_GID && left_expand[wall_gid]) {
                int gid = export_trim_gid_at_cell(gx, gy, wall_gid, color, areas->doors, areas->door_count);
                if (gid) trim_layer[i] = gid;
            }
        }
        gx = door->x + door_w + 1;
        if (gx < w) {
            i = gy * w + gx;
            int wall_gid = d->tiled_walls[i];
            if (wall_gid > 0 && wall_gid < MAX_WALL_GID && right_expand[wall_gid]) {
                int gid = export_trim_gid_at_cell(gx, gy, wall_gid, color, areas->doors, areas->door_count);
                if (gid) trim_layer[i] = gid;
            }
        }
    }
    return trim_layer;
}

char *export_build_door_trim_csv(const Dungeon *d, const Areas *areas) {
    int *trim_layer = export_build_door_trim_layer(d, areas);
    if (!trim_layer) return NULL;
    int w = d->grid.width;
    int h = d->grid.height;
    int len = w * h;

    size_t trimCsvCap = (size_t)len * 8;
    char *trimCsv = (char *)malloc(trimCsvCap);
    if (!trimCsv) { free(trim_layer); return NULL; }

    size_t trimCsvLen = 0;
    trimCsv[0] = '\0';
    for (int i = 0; i < len; ++i) {
        char buf[32];
        int n = snprintf(buf, sizeof(buf), "%d", trim_layer[i]);
        if (trimCsvLen + (size_t)n + 2 > trimCsvCap) break;
        memcpy(trimCsv + trimCsvLen, buf, (size_t)n);
        trimCsvLen += (size_t)n;
        if (i != len - 1) trimCsv[trimCsvLen++] = ',';
    }
    trimCsv[trimCsvLen] = '\0';
    free(trim_layer);
    return trimCsv;
}
