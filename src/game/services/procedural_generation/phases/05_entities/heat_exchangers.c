// Heat-exchanger objective placement. Mirrors drones.c's back-wall search
// (interior-floor tile with a plain wall directly above) but emits a single
// entity per spot and runs unconditionally — no gameplay system consumes it
// yet, so this is purely a visual + future-objective stub.

#include "internal.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>

typedef struct { int x, y, room_id, wall_idx; } HeatSpot;

static const RoomMeta *g_meta_ctx;
static int cmp_room_shim(const void *va, const void *vb) {
    int a = *(const int *)va;
    int b = *(const int *)vb;
    double ia = g_meta_ctx[a].importance;
    double ib = g_meta_ctx[b].importance;
    if (ib > ia) return 1;
    if (ib < ia) return -1;
    return a - b;
}

typedef struct {
    int x, y, room_id, wall_idx;
    int score;
} ScoredHeat;

static int cmp_scored_heat(const void *va, const void *vb) {
    const ScoredHeat *a = (const ScoredHeat *)va;
    const ScoredHeat *b = (const ScoredHeat *)vb;
    if (b->score != a->score) return b->score - a->score;
    if (a->y != b->y) return a->y - b->y;
    return a->x - b->x;
}

void place_emit_heat_exchangers(const PlaceCtx *ctx, BlockedCells *blocked,
                                const PlacementOpts *opts, PlacementRng *rng,
                                Placement *out) {
    int budget = opts->max_objectives;
    if (budget <= 0) return;

    int w = ctx->w;
    int h = ctx->h;
    int *walls = ctx->dungeon->tiled_walls;
    if (!walls) return;

    int cap = 64, count = 0;
    HeatSpot *spots = (HeatSpot *)malloc(sizeof(HeatSpot) * (size_t)cap);
    if (!spots) return;

    for (int r = 1; r < h; ++r) {
        for (int c = 0; c < w; ++c) {
            if (!place_is_interior_floor(ctx, c, r)) continue;
            int room_id = ctx->tile_to_room_id[r * w + c];
            if (room_id < 0) continue;
            int wall_idx = (r - 1) * w + c;
            if (walls[wall_idx] != PLACEMENT_PLAIN_WALL) continue;
            if (blocked_has(blocked, wall_idx)) continue;
            if (count == cap) {
                cap *= 2;
                HeatSpot *ns = (HeatSpot *)realloc(spots, sizeof(HeatSpot) * (size_t)cap);
                if (!ns) { free(spots); return; }
                spots = ns;
            }
            spots[count].x = c;
            spots[count].y = r;
            spots[count].room_id = room_id;
            spots[count].wall_idx = wall_idx;
            count++;
        }
    }
    if (count == 0) { free(spots); return; }

    int rc = ctx->room_count > 0 ? ctx->room_count : 1;
    int *per_room = (int *)calloc((size_t)rc, sizeof(int));
    if (!per_room) { free(spots); return; }
    for (int i = 0; i < count; ++i) {
        if (spots[i].room_id >= 0 && spots[i].room_id < rc) per_room[spots[i].room_id]++;
    }

    int *rooms = (int *)malloc(sizeof(int) * (size_t)rc);
    int room_count = 0;
    unsigned char *seen = (unsigned char *)calloc((size_t)rc, 1);
    if (!rooms || !seen) { free(spots); free(per_room); free(rooms); free(seen); return; }

    for (int i = 0; i < ctx->areas->room_count; ++i) {
        int rid = ctx->areas->rooms[i].room_id;
        if (rid < 0 || rid >= rc || seen[rid]) continue;
        seen[rid] = 1;
        if (ctx->areas->room_meta[rid].area_type == AREA_TYPE_START) continue;
        if (per_room[rid] <= 0) continue;
        rooms[room_count++] = rid;
    }
    free(seen);
    free(per_room);

    if (room_count == 0) { free(spots); free(rooms); return; }

    g_meta_ctx = ctx->areas->room_meta;
    qsort(rooms, (size_t)room_count, sizeof(int), cmp_room_shim);
    g_meta_ctx = NULL;

    int min_d = opts->drone_min_tile_distance > 0 ? opts->drone_min_tile_distance : 0;
    long min_sq = (long)min_d * (long)min_d;

    int placed_cap = budget < 64 ? budget : 64;
    PlaceTile *placed_spots = (PlaceTile *)malloc(sizeof(PlaceTile) * (size_t)placed_cap);
    int placed_count = 0;
    if (!placed_spots) { free(spots); free(rooms); return; }

    for (int ri = 0; ri < room_count && placed_count < budget; ++ri) {
        int room_id = rooms[ri];

        int rects_cap = 8, rects_count = 0;
        RoomAreaRect *rects = (RoomAreaRect *)malloc(sizeof(RoomAreaRect) * (size_t)rects_cap);
        if (!rects) break;
        for (int i = 0; i < ctx->areas->room_count; ++i) {
            if (ctx->areas->rooms[i].room_id != room_id) continue;
            if (rects_count == rects_cap) {
                rects_cap *= 2;
                RoomAreaRect *nr = (RoomAreaRect *)realloc(rects, sizeof(RoomAreaRect) * (size_t)rects_cap);
                if (!nr) { free(rects); rects = NULL; break; }
                rects = nr;
            }
            rects[rects_count++] = ctx->areas->rooms[i];
        }
        if (!rects || rects_count == 0) { free(rects); continue; }

        int scap = 16, scount = 0;
        ScoredHeat *usable = (ScoredHeat *)malloc(sizeof(ScoredHeat) * (size_t)scap);
        if (!usable) { free(rects); continue; }
        for (int i = 0; i < count; ++i) {
            if (spots[i].room_id != room_id) continue;
            if (blocked_has(blocked, spots[i].wall_idx)) continue;
            if (min_sq > 0) {
                bool too_close = false;
                for (int k = 0; k < placed_count; ++k) {
                    long dx = spots[i].x - placed_spots[k].x;
                    long dy = spots[i].y - placed_spots[k].y;
                    if (dx * dx + dy * dy < min_sq) { too_close = true; break; }
                }
                if (too_close) continue;
            }
            if (scount == scap) {
                scap *= 2;
                ScoredHeat *nu = (ScoredHeat *)realloc(usable, sizeof(ScoredHeat) * (size_t)scap);
                if (!nu) { free(usable); usable = NULL; break; }
                usable = nu;
            }
            usable[scount].x = spots[i].x;
            usable[scount].y = spots[i].y;
            usable[scount].room_id = spots[i].room_id;
            usable[scount].wall_idx = spots[i].wall_idx;
            usable[scount].score = place_tile_center_score(spots[i].x, spots[i].y, rects, rects_count);
            scount++;
        }
        free(rects);
        if (!usable || scount == 0) { free(usable); continue; }

        qsort(usable, (size_t)scount, sizeof(ScoredHeat), cmp_scored_heat);
        int top_n = (int)((scount * 3 + 9) / 10);
        if (top_n < 1) top_n = 1;
        if (top_n > scount) top_n = scount;
        int pick = (int)(placement_rng_next(rng) * (double)top_n);
        if (pick < 0) pick = 0;
        if (pick >= top_n) pick = top_n - 1;
        ScoredHeat *spot = &usable[pick];

        if (placed_count == placed_cap) {
            placed_cap *= 2;
            PlaceTile *np = (PlaceTile *)realloc(placed_spots, sizeof(PlaceTile) * (size_t)placed_cap);
            if (!np) { free(usable); break; }
            placed_spots = np;
        }
        placed_spots[placed_count].x = spot->x;
        placed_spots[placed_count].y = spot->y;
        placed_count++;
        blocked_add(blocked, spot->wall_idx);

        bool is_solar = placement_rng_next(rng) < 0.5;
        const char *prefab_path = is_solar ? PREFAB_SOLAR_PANEL : PREFAB_HEAT_EXCHANGER;
        const char *name_prefix = is_solar ? "solar_panel" : "heat_exchanger";

        PlacedEntity *ent = placement_push_entity(out);
        if (ent) {
            snprintf(ent->name, sizeof(ent->name), "%s_room_%d", name_prefix, room_id);
            snprintf(ent->prefab, sizeof(ent->prefab), "%s", prefab_path);
            ent->x = spot->x * 32.0;
            ent->y = spot->y * 32.0;
            ent->w = 32;
            ent->h = 2;
        }

        free(usable);
    }

    out->objective_count = placed_count;
    free(placed_spots);
    free(rooms);
    free(spots);
}
