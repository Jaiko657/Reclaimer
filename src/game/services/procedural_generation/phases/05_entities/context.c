// Build the derived lookup tables used by every entity-placement sub-step.
// index, door tile bitmap, and a packed room neighbour graph from the door
// list.
#include "internal.h"

#include <stdlib.h>
#include <string.h>

#include "../../dynarray.h"

// Helper: get GID from walls layer; 0 for out-of-bounds.
static int wall_at(const PlaceCtx *ctx, int x, int y) {
    if (x < 0 || y < 0 || x >= ctx->w || y >= ctx->h) return 0;
    if (!ctx->dungeon->tiled_walls) return 0;
    return ctx->dungeon->tiled_walls[y * ctx->w + x];
}

bool place_is_floor(const PlaceCtx *ctx, int x, int y) {
    CellType c = grid_get(&ctx->dungeon->grid, x, y);
    return c == CELL_ROOM || c == CELL_HALL;
}

bool place_is_interior_floor(const PlaceCtx *ctx, int x, int y) {
    if (!place_is_floor(ctx, x, y)) return false;
    int i = place_idx(ctx, x, y);
    if (ctx->door_tiles[i]) return false;
    for (int dy = -1; dy <= 1; ++dy) {
        for (int dx = -1; dx <= 1; ++dx) {
            if (dx == 0 && dy == 0) continue;
            int nx = x + dx, ny = y + dy;
            if (nx < 0 || ny < 0 || nx >= ctx->w || ny >= ctx->h) continue;
            if (ctx->door_tiles[ny * ctx->w + nx]) return false;
        }
    }
    return true;
}

bool place_ctx_build(PlaceCtx *ctx, const Dungeon *d, const Areas *areas) {
    memset(ctx, 0, sizeof(*ctx));
    ctx->dungeon = d;
    ctx->areas = areas;
    ctx->w = d->grid.width;
    ctx->h = d->grid.height;
    ctx->room_count = areas->room_meta_count;

    size_t cells = (size_t)ctx->w * (size_t)ctx->h;
    ctx->tile_to_room_id = (int *)malloc(cells * sizeof(int));
    ctx->door_tiles = (unsigned char *)calloc(cells, 1);
    if (!ctx->tile_to_room_id || !ctx->door_tiles) goto oom;
    for (size_t i = 0; i < cells; ++i) ctx->tile_to_room_id[i] = -1;

    for (int i = 0; i < areas->room_count; ++i) {
        const RoomAreaRect *r = &areas->rooms[i];
        for (int yy = r->y; yy < r->y + r->h; ++yy) {
            for (int xx = r->x; xx < r->x + r->w; ++xx) {
                if (xx < 0 || yy < 0 || xx >= ctx->w || yy >= ctx->h) continue;
                ctx->tile_to_room_id[yy * ctx->w + xx] = r->room_id;
            }
        }
    }

    for (int i = 0; i < areas->door_count; ++i) {
        const DoorAreaRect *dr = &areas->doors[i];
        int dw = dr->w > 0 ? dr->w : 1;
        int dh = dr->h > 0 ? dr->h : 1;
        for (int yy = dr->y; yy < dr->y + dh; ++yy) {
            for (int xx = dr->x; xx < dr->x + dw; ++xx) {
                if (xx < 0 || yy < 0 || xx >= ctx->w || yy >= ctx->h) continue;
                ctx->door_tiles[yy * ctx->w + xx] = 1;
            }
        }
    }

    // --- Neighbour graph from doors. We build per-room sets first (keyed by
    // room id into a small "seen" bitmap) then flatten into packed arrays to
    // match the way chooseSecuritySpot iterates. ---
    int rc = ctx->room_count > 0 ? ctx->room_count : 1;
    ctx->neighbor_offset = (int *)calloc((size_t)rc + 1, sizeof(int));
    ctx->neighbor_count = (int *)calloc((size_t)rc, sizeof(int));
    if (!ctx->neighbor_offset || !ctx->neighbor_count) goto oom;

    // First pass: count unique neighbours per room using a "last seen this
    // pair" trick — we store pairs and deduplicate afterwards by sorting.
    int max_pairs = areas->door_count * 2 + 4;
    int *pairs_room = (int *)malloc(sizeof(int) * (size_t)max_pairs);
    int *pairs_other = (int *)malloc(sizeof(int) * (size_t)max_pairs);
    if (!pairs_room || !pairs_other) { free(pairs_room); free(pairs_other); goto oom; }
    int pair_count = 0;
    for (int i = 0; i < areas->door_count; ++i) {
        const DoorAreaRect *dr = &areas->doors[i];
        int a = dr->room_a, b = dr->room_b;
        if (a < 0 || b < 0) continue;
        if (a >= rc || b >= rc) continue;
        pairs_room[pair_count] = a; pairs_other[pair_count++] = b;
        pairs_room[pair_count] = b; pairs_other[pair_count++] = a;
    }

    // first occurrence of each (room, other). This 
    // `neighbors.get(a).add(b)` where Set keeps insertion order.
    ctx->neighbor_data = (int *)malloc(sizeof(int) * (size_t)(pair_count > 0 ? pair_count : 1));
    if (!ctx->neighbor_data) { free(pairs_room); free(pairs_other); goto oom; }

    // Temporary per-room dynamic lists so we can append in order, then flatten.
    int **per_room = (int **)calloc((size_t)rc, sizeof(int *));
    int *per_room_count = (int *)calloc((size_t)rc, sizeof(int));
    int *per_room_cap = (int *)calloc((size_t)rc, sizeof(int));
    if (!per_room || !per_room_count || !per_room_cap) {
        free(per_room); free(per_room_count); free(per_room_cap);
        free(pairs_room); free(pairs_other); goto oom;
    }
    for (int i = 0; i < pair_count; ++i) {
        int r = pairs_room[i];
        int o = pairs_other[i];
        bool seen = false;
        for (int k = 0; k < per_room_count[r]; ++k) {
            if (per_room[r][k] == o) { seen = true; break; }
        }
        if (seen) continue;
        if (per_room_count[r] == per_room_cap[r]) {
            int nc = per_room_cap[r] == 0 ? 4 : per_room_cap[r] * 2;
            int *np = (int *)realloc(per_room[r], sizeof(int) * (size_t)nc);
            if (!np) {
                for (int j = 0; j < rc; ++j) free(per_room[j]);
                free(per_room); free(per_room_count); free(per_room_cap);
                free(pairs_room); free(pairs_other); goto oom;
            }
            per_room[r] = np;
            per_room_cap[r] = nc;
        }
        per_room[r][per_room_count[r]++] = o;
    }

    for (int i = 0; i < rc; ++i) ctx->neighbor_count[i] = per_room_count[i];
    for (int i = 0; i < rc; ++i) {
        ctx->neighbor_offset[i + 1] = ctx->neighbor_offset[i] + ctx->neighbor_count[i];
    }
    for (int i = 0; i < rc; ++i) {
        for (int k = 0; k < per_room_count[i]; ++k) {
            ctx->neighbor_data[ctx->neighbor_offset[i] + k] = per_room[i][k];
        }
        free(per_room[i]);
    }
    free(per_room);
    free(per_room_count);
    free(per_room_cap);
    free(pairs_room);
    free(pairs_other);

    (void)wall_at; // keeps the helper available for other TUs without warning.
    return true;

oom:
    place_ctx_free(ctx);
    return false;
}

void place_ctx_free(PlaceCtx *ctx) {
    if (!ctx) return;
    free(ctx->tile_to_room_id);
    free(ctx->door_tiles);
    free(ctx->neighbor_offset);
    free(ctx->neighbor_count);
    free(ctx->neighbor_data);
    memset(ctx, 0, sizeof(*ctx));
}

int place_tile_center_score(int x, int y, const RoomAreaRect *rects, int rect_count) {
    int best = -1;
    for (int i = 0; i < rect_count; ++i) {
        const RoomAreaRect *r = &rects[i];
        if (x < r->x || x >= r->x + r->w) continue;
        if (y < r->y || y >= r->y + r->h) continue;
        int dx1 = x - r->x;
        int dx2 = r->x + r->w - 1 - x;
        int dy1 = y - r->y;
        int dy2 = r->y + r->h - 1 - y;
        int d = dx1;
        if (dx2 < d) d = dx2;
        if (dy1 < d) d = dy1;
        if (dy2 < d) d = dy2;
        if (d > best) best = d;
    }
    return best;
}

// --- Pick a floor tile within a single room, weighted towards the centre ---

typedef struct {
    int x, y;
    int score;
} ScoredTile;

static int cmp_scored_tile(const void *va, const void *vb) {
    const ScoredTile *a = (const ScoredTile *)va;
    const ScoredTile *b = (const ScoredTile *)vb;
    if (b->score != a->score) return b->score - a->score;
    if (a->y != b->y) return a->y - b->y;
    return a->x - b->x;
}

bool place_pick_floor_tile_in_room(int room_id, const PlaceCtx *ctx, PlacementRng *rng,
                                   const PlaceTile *avoid_list, int avoid_count,
                                   int avoid_min_dist, PlaceTile *out) {
    // Gather every rect belonging to this room. Typical rooms are decomposed
    // into a handful of rects at most, so a linear scan is fine here.
    const Areas *areas = ctx->areas;
    const RoomAreaRect *rects_all = areas->rooms;
    int rects_cap = 16;
    RoomAreaRect *rects = (RoomAreaRect *)malloc(sizeof(RoomAreaRect) * (size_t)rects_cap);
    if (!rects) return false;
    int rects_count = 0;
    for (int i = 0; i < areas->room_count; ++i) {
        if (rects_all[i].room_id != room_id) continue;
        if (rects_count == rects_cap) {
            rects_cap *= 2;
            RoomAreaRect *nr = (RoomAreaRect *)realloc(rects, sizeof(RoomAreaRect) * (size_t)rects_cap);
            if (!nr) { free(rects); return false; }
            rects = nr;
        }
        rects[rects_count++] = rects_all[i];
    }
    if (rects_count == 0) { free(rects); return false; }

    // Collect candidate tiles, deduped across overlapping rects.
    int tiles_cap = 64, tiles_count = 0;
    ScoredTile *tiles = (ScoredTile *)malloc(sizeof(ScoredTile) * (size_t)tiles_cap);
    unsigned char *seen = (unsigned char *)calloc((size_t)ctx->w * (size_t)ctx->h, 1);
    if (!tiles || !seen) { free(tiles); free(seen); free(rects); return false; }

    for (int i = 0; i < rects_count; ++i) {
        const RoomAreaRect *r = &rects[i];
        for (int yy = r->y; yy < r->y + r->h; ++yy) {
            for (int xx = r->x; xx < r->x + r->w; ++xx) {
                if (xx < 0 || yy < 0 || xx >= ctx->w || yy >= ctx->h) continue;
                int idx = yy * ctx->w + xx;
                if (seen[idx]) continue;
                seen[idx] = 1;
                if (!place_is_interior_floor(ctx, xx, yy)) continue;
                if (avoid_min_dist > 0 && avoid_count > 0 && avoid_list) {
                    bool too_close = false;
                    long min_sq = (long)avoid_min_dist * (long)avoid_min_dist;
                    for (int k = 0; k < avoid_count; ++k) {
                        long dx = xx - avoid_list[k].x;
                        long dy = yy - avoid_list[k].y;
                        if (dx * dx + dy * dy < min_sq) { too_close = true; break; }
                    }
                    if (too_close) continue;
                }
                if (tiles_count == tiles_cap) {
                    tiles_cap *= 2;
                    ScoredTile *nt = (ScoredTile *)realloc(tiles, sizeof(ScoredTile) * (size_t)tiles_cap);
                    if (!nt) { free(tiles); free(seen); free(rects); return false; }
                    tiles = nt;
                }
                tiles[tiles_count].x = xx;
                tiles[tiles_count].y = yy;
                tiles[tiles_count].score = place_tile_center_score(xx, yy, rects, rects_count);
                tiles_count++;
            }
        }
    }
    free(seen);
    if (tiles_count == 0) { free(tiles); free(rects); return false; }

    qsort(tiles, (size_t)tiles_count, sizeof(ScoredTile), cmp_scored_tile);
    int top_n = (int)((tiles_count * 3 + 9) / 10); // ceil(n * 0.3) for n>=0
    if (top_n < 1) top_n = 1;
    if (top_n > tiles_count) top_n = tiles_count;
    int pick = (int)(placement_rng_next(rng) * (double)top_n);
    if (pick < 0) pick = 0;
    if (pick >= top_n) pick = top_n - 1;
    out->x = tiles[pick].x;
    out->y = tiles[pick].y;
    free(tiles);
    free(rects);
    return true;
}
