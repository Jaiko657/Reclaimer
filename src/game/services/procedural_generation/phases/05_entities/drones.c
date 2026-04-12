// Drone + security-node pair placement. For every interior-floor tile that
// has a plain wall directly above it, we have a candidate "node spot". We
// then pick one spot per eligible room, ordered by room importance, and
// constrained by a minimum tile distance between picks

#include "internal.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>

typedef struct { int x, y, room_id, wall_idx; } NodeSpot;

static int cmp_room_by_importance(const void *va, const void *vb, const RoomMeta *meta) {
    int a = *(const int *)va;
    int b = *(const int *)vb;
    double ia = meta[a].importance;
    double ib = meta[b].importance;
    if (ib > ia) return 1;
    if (ib < ia) return -1;
    return a - b;
}

static const RoomMeta *g_meta_ctx; // used by the thin qsort shim below
static int cmp_room_shim(const void *va, const void *vb) {
    return cmp_room_by_importance(va, vb, g_meta_ctx);
}

typedef struct {
    int x, y, room_id, wall_idx;
    int score;
} ScoredNode;

static int cmp_scored_node(const void *va, const void *vb) {
    const ScoredNode *a = (const ScoredNode *)va;
    const ScoredNode *b = (const ScoredNode *)vb;
    if (b->score != a->score) return b->score - a->score;
    if (a->y != b->y) return a->y - b->y;
    return a->x - b->x;
}

void place_emit_drones(const PlaceCtx *ctx, BlockedCells *blocked,
                       const PlacementOpts *opts, PlacementRng *rng,
                       const char *security_system_name, Placement *out) {
    if (!security_system_name || !security_system_name[0]) return;
    int w = ctx->w;
    int h = ctx->h;
    int *walls = ctx->dungeon->tiled_walls;
    if (!walls) return;

    // Gather every (x,y,room_id,wall_idx) where wall_idx points to a plain
    // wall directly above an interior floor tile.
    int cap = 64, count = 0;
    NodeSpot *spots = (NodeSpot *)malloc(sizeof(NodeSpot) * (size_t)cap);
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
                NodeSpot *ns = (NodeSpot *)realloc(spots, sizeof(NodeSpot) * (size_t)cap);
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

    // Bucket spots by room id.
    int rc = ctx->room_count > 0 ? ctx->room_count : 1;
    int *per_room = (int *)calloc((size_t)rc, sizeof(int));
    if (!per_room) { free(spots); return; }
    for (int i = 0; i < count; ++i) {
        if (spots[i].room_id >= 0 && spots[i].room_id < rc) per_room[spots[i].room_id]++;
    }

    // Build ordered room candidate list: every non-start room with >= 1 spot,
    // sorted by importance desc then room_id asc.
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

    // Walk rooms in priority order, placing at most `drone_pairs` pairs and
    // enforcing a minimum squared tile distance from every previously placed
    // spot. Within each room, candidates are ranked by centre-score just like
    // player/thief placement.
    int budget = opts->drone_pairs < 0 ? INT_MAX : opts->drone_pairs;
    int min_d = opts->drone_min_tile_distance > 0 ? opts->drone_min_tile_distance : 0;
    long min_sq = (long)min_d * (long)min_d;

    int placed_cap = budget > 0 && budget < 64 ? budget : 64;
    PlaceTile *placed_spots = (PlaceTile *)malloc(sizeof(PlaceTile) * (size_t)placed_cap);
    int placed_count = 0;
    if (!placed_spots) { free(spots); free(rooms); return; }

    for (int ri = 0; ri < room_count && placed_count < budget; ++ri) {
        int room_id = rooms[ri];

        // Collect this room's rect list (for centre-score tiebreaking).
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

        // Filter this room's spots by blocking + min-distance, then score.
        int scap = 16, scount = 0;
        ScoredNode *usable = (ScoredNode *)malloc(sizeof(ScoredNode) * (size_t)scap);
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
                ScoredNode *nu = (ScoredNode *)realloc(usable, sizeof(ScoredNode) * (size_t)scap);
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

        qsort(usable, (size_t)scount, sizeof(ScoredNode), cmp_scored_node);
        int top_n = (int)((scount * 3 + 9) / 10); // ceil(n*0.3)
        if (top_n < 1) top_n = 1;
        if (top_n > scount) top_n = scount;
        int pick = (int)(placement_rng_next(rng) * (double)top_n);
        if (pick < 0) pick = 0;
        if (pick >= top_n) pick = top_n - 1;
        ScoredNode *spot = &usable[pick];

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

        char drone_name[64];
        char node_name[64];
        snprintf(drone_name, sizeof(drone_name), "drone_room_%d", room_id);
        snprintf(node_name,  sizeof(node_name),  "security_node_room_%d", room_id);

        PlacedEntity *drone = placement_push_entity(out);
        if (drone) {
            snprintf(drone->name, sizeof(drone->name), "%s", drone_name);
            snprintf(drone->prefab, sizeof(drone->prefab), "%s", PREFAB_DRONE);
            drone->x = spot->x * 32.0 + 8.5;
            drone->y = spot->y * 32.0 + 10.5;
            drone->w = 16;
            drone->h = 16;
            entity_add_prop_string(drone, "base_name", node_name);
        }
        PlacedEntity *node = placement_push_entity(out);
        if (node) {
            snprintf(node->name, sizeof(node->name), "%s", node_name);
            snprintf(node->prefab, sizeof(node->prefab), "%s", PREFAB_SECURITY_NODE);
            node->x = spot->x * 32.0;
            node->y = spot->y * 32.0;
            node->w = 32;
            node->h = 2;
            entity_add_prop_string(node, "report_forwarding_entity", security_system_name);
        }

        free(usable);
    }

    out->drone_pairs = placed_count;
    free(placed_spots);
    free(rooms);
    free(spots);
}
