// Small utilities shared across the phase-05 sub-steps: blocked-wall bitmap,
// entity/patch append helpers, the north-wall-run scanner, and the door-trim
// agree on which wall cells are already taken).

#include "internal.h"
#include "../06_export/internal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// --- BlockedCells ----------------------------------------------------------

void blocked_init(BlockedCells *b, int len) {
    b->bits = (unsigned char *)calloc((size_t)(len > 0 ? len : 1), 1);
    b->len = len;
}

void blocked_free(BlockedCells *b) {
    if (!b) return;
    free(b->bits);
    b->bits = NULL;
    b->len = 0;
}

void place_build_blocked_wall_cells(const Dungeon *d, const Areas *areas, BlockedCells *out) {
    int len = d->grid.width * d->grid.height;
    blocked_init(out, len);
    int *trim_layer = export_build_door_trim_layer(d, areas);
    if (!trim_layer) return;
    for (int i = 0; i < len; ++i) {
        if (trim_layer[i] != 0) out->bits[i] = 1;
    }
    free(trim_layer);
}

// --- Placement append helpers ---------------------------------------------

PlacedEntity *placement_push_entity(Placement *out) {
    if (out->entity_count == out->entity_cap) {
        int cap = out->entity_cap ? out->entity_cap * 2 : 16;
        PlacedEntity *ne = (PlacedEntity *)realloc(out->entities, sizeof(PlacedEntity) * (size_t)cap);
        if (!ne) return NULL;
        out->entities = ne;
        out->entity_cap = cap;
    }
    PlacedEntity *e = &out->entities[out->entity_count++];
    memset(e, 0, sizeof(*e));
    return e;
}

void placement_push_wall_patch(Placement *out, int x, int y, int gid) {
    if (out->walls_patch_count == out->walls_patch_cap) {
        int cap = out->walls_patch_cap ? out->walls_patch_cap * 2 : 8;
        WallPatch *np = (WallPatch *)realloc(out->walls_patch, sizeof(WallPatch) * (size_t)cap);
        if (!np) return;
        out->walls_patch = np;
        out->walls_patch_cap = cap;
    }
    out->walls_patch[out->walls_patch_count].x = x;
    out->walls_patch[out->walls_patch_count].y = y;
    out->walls_patch[out->walls_patch_count].gid = gid;
    out->walls_patch_count++;
}

static void prop_set_name(EntityProp *p, const char *name) {
    size_t n = strlen(name);
    if (n >= sizeof(p->name)) n = sizeof(p->name) - 1;
    memcpy(p->name, name, n);
    p->name[n] = '\0';
}

void entity_add_prop_string(PlacedEntity *e, const char *name, const char *value) {
    if (e->prop_count >= ENTITY_MAX_PROPS) return;
    EntityProp *p = &e->props[e->prop_count++];
    memset(p, 0, sizeof(*p));
    prop_set_name(p, name);
    p->type = ENTITY_PROP_STRING;
    size_t n = strlen(value);
    if (n >= sizeof(p->str)) n = sizeof(p->str) - 1;
    memcpy(p->str, value, n);
    p->str[n] = '\0';
}

void entity_add_prop_int(PlacedEntity *e, const char *name, int32_t value) {
    if (e->prop_count >= ENTITY_MAX_PROPS) return;
    EntityProp *p = &e->props[e->prop_count++];
    memset(p, 0, sizeof(*p));
    prop_set_name(p, name);
    p->type = ENTITY_PROP_INT;
    p->ival = value;
}

void entity_add_prop_float(PlacedEntity *e, const char *name, double value) {
    if (e->prop_count >= ENTITY_MAX_PROPS) return;
    EntityProp *p = &e->props[e->prop_count++];
    memset(p, 0, sizeof(*p));
    prop_set_name(p, name);
    p->type = ENTITY_PROP_FLOAT;
    p->fval = value;
}

// --- North-wall run finder -------------------------------------------------

int place_find_north_wall_runs(const PlaceCtx *ctx, const BlockedCells *blocked,
                               PlaceWallRun **out_runs) {
    int cap = 32, count = 0;
    PlaceWallRun *runs = (PlaceWallRun *)malloc(sizeof(PlaceWallRun) * (size_t)cap);
    if (!runs) { *out_runs = NULL; return 0; }

    int w = ctx->w;
    int *walls = ctx->dungeon->tiled_walls;

    for (int r = 1; r < ctx->h - 1; ++r) {
        int run_start = -1;
        int run_room = -1;
        for (int c = 0; c <= w; ++c) {
            bool ok = false;
            int rid = -1;
            if (c < w) {
                int i = r * w + c;
                int wall_here = walls ? walls[i] : 0;
                int wall_above = (r - 1 >= 0 && walls) ? walls[(r - 1) * w + c] : 0;
                CellType cell_below = grid_get(&ctx->dungeon->grid, c, r + 1);
                bool is_plain_wall = wall_here == PLACEMENT_PLAIN_WALL;
                bool no_wall_above = wall_above == 0;
                bool floor_below = cell_below == CELL_ROOM;
                bool cell_clear = !blocked_has(blocked, i);
                if (is_plain_wall && no_wall_above && floor_below && cell_clear) {
                    int below_idx = (r + 1) * w + c;
                    rid = ctx->tile_to_room_id[below_idx];
                    if (rid >= 0) {
                        if (run_start < 0 || rid == run_room) ok = true;
                    }
                }
            }
            if (ok) {
                if (run_start < 0) {
                    run_start = c;
                    run_room = rid;
                }
            } else {
                if (run_start >= 0) {
                    if (count == cap) {
                        cap *= 2;
                        PlaceWallRun *nr = (PlaceWallRun *)realloc(runs, sizeof(PlaceWallRun) * (size_t)cap);
                        if (!nr) { free(runs); *out_runs = NULL; return 0; }
                        runs = nr;
                    }
                    runs[count].row = r;
                    runs[count].col_start = run_start;
                    runs[count].length = c - run_start;
                    runs[count].room_id = run_room;
                    count++;
                }
                run_start = -1;
                run_room = -1;
            }
        }
    }

    *out_runs = runs;
    return count;
}
