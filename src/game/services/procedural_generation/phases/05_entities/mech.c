// Mech alcove placement. Picks the best 3-wide north-wall run (favouring
// junctions/corridors over deadends, higher importance, centred on the run)
// and imprints the two mech layers plus the wall patch

#include "internal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    int wall_row;
    int wall_col_start;
    int room_id;
    int run_length;
    int offset;
    AreaType area_type;
    double importance;
    double score;
} MechCandidate;

static double score_candidate(const MechCandidate *c) {
    double s = 0.0;
    if (c->area_type == AREA_TYPE_JUNCTION) s += 1500.0;
    else if (c->area_type == AREA_TYPE_CORRIDOR) s += 1000.0;
    else if (c->area_type == AREA_TYPE_DEADEND) s -= 200.0;
    s -= c->wall_row * 5.0;
    int run_len_clamped = c->run_length < 12 ? c->run_length : 12;
    s += run_len_clamped * 8.0;
    double ideal_off = (c->run_length - 3) / 2.0;
    double delta = c->offset - ideal_off;
    if (delta < 0) delta = -delta;
    s -= delta * 6.0;
    double imp = c->importance < 30.0 ? c->importance : 30.0;
    s += imp * 0.5;
    return s;
}

static int cmp_mech_candidate(const void *va, const void *vb) {
    const MechCandidate *a = (const MechCandidate *)va;
    const MechCandidate *b = (const MechCandidate *)vb;
    if (b->score > a->score) return 1;
    if (b->score < a->score) return -1;
    if (a->wall_row != b->wall_row) return a->wall_row - b->wall_row;
    return a->wall_col_start - b->wall_col_start;
}

bool place_choose_mech_spot(const PlaceCtx *ctx, const BlockedCells *blocked,
                            MechSpot *out) {
    PlaceWallRun *runs = NULL;
    int run_count = place_find_north_wall_runs(ctx, blocked, &runs);
    if (run_count == 0) { free(runs); return false; }

    int cap = 32, count = 0;
    MechCandidate *cands = (MechCandidate *)malloc(sizeof(MechCandidate) * (size_t)cap);
    if (!cands) { free(runs); return false; }

    for (int i = 0; i < run_count; ++i) {
        const PlaceWallRun *run = &runs[i];
        if (run->length < 3) continue;
        const RoomMeta *meta = NULL;
        if (run->room_id >= 0 && run->room_id < ctx->areas->room_meta_count)
            meta = &ctx->areas->room_meta[run->room_id];
        AreaType type = meta ? meta->area_type : AREA_TYPE_DEADEND;
        if (meta && meta->area_type == AREA_TYPE_START) continue;
        for (int off = 0; off + 3 <= run->length; ++off) {
            if (count == cap) {
                cap *= 2;
                MechCandidate *nc = (MechCandidate *)realloc(cands, sizeof(MechCandidate) * (size_t)cap);
                if (!nc) { free(cands); free(runs); return false; }
                cands = nc;
            }
            MechCandidate *c = &cands[count++];
            c->wall_row = run->row;
            c->wall_col_start = run->col_start + off;
            c->room_id = run->room_id;
            c->run_length = run->length;
            c->offset = off;
            c->area_type = type;
            c->importance = meta ? meta->importance : 0.0;
            c->score = 0.0;
        }
    }
    free(runs);

    if (count == 0) { free(cands); return false; }

    for (int i = 0; i < count; ++i) cands[i].score = score_candidate(&cands[i]);
    qsort(cands, (size_t)count, sizeof(MechCandidate), cmp_mech_candidate);

    out->wall_row = cands[0].wall_row;
    out->wall_col_start = cands[0].wall_col_start;
    out->room_id = cands[0].room_id;
    free(cands);
    return true;
}

bool place_emit_mech(Dungeon *d, const PlaceCtx *ctx, const MechSpot *mech,
                     BlockedCells *blocked, Placement *out, char *out_name, size_t name_cap) {
    int w = ctx->w;
    size_t cells = (size_t)w * (size_t)ctx->h;

    int *mech_trim = (int *)calloc(cells, sizeof(int));
    int *mech_cont = (int *)calloc(cells, sizeof(int));
    if (!mech_trim || !mech_cont) {
        free(mech_trim); free(mech_cont);
        return false;
    }

    const int walls[3] = { MECH_WALL_GID_LEFT, MECH_WALL_GID_CENTER, MECH_WALL_GID_RIGHT };
    const int trims[3] = { MECH_TRIM_GID_LEFT, MECH_TRIM_GID_CENTER, MECH_TRIM_GID_RIGHT };

    for (int i = 0; i < 3; ++i) {
        int x = mech->wall_col_start + i;
        int y = mech->wall_row;
        int cell = y * w + x;
        placement_push_wall_patch(out, x, y, walls[i]);
        if (d->tiled_walls) d->tiled_walls[cell] = walls[i];
        mech_trim[cell] = trims[i];
        blocked_add(blocked, cell);
    }

    // Container caps go above+below the left and right columns of the alcove.
    int base_cell = mech->wall_row * w + mech->wall_col_start;
    mech_cont[base_cell]     = MECH_CONTAINER_TOP;
    mech_cont[base_cell + 2] = MECH_CONTAINER_TOP;
    if (mech->wall_row + 1 < ctx->h) {
        int below = (mech->wall_row + 1) * w;
        mech_cont[below + mech->wall_col_start]     = MECH_CONTAINER_BOTTOM;
        mech_cont[below + mech->wall_col_start + 2] = MECH_CONTAINER_BOTTOM;
    }

    out->mech_trim = mech_trim;
    out->mech_containers = mech_cont;

    snprintf(out_name, name_cap, "mech_room_%d", mech->room_id);

    PlacedEntity *e = placement_push_entity(out);
    if (!e) return false;
    snprintf(e->name, sizeof(e->name), "%s", out_name);
    snprintf(e->prefab, sizeof(e->prefab), "%s", PREFAB_MECH);
    e->x = (mech->wall_col_start + 1) * 32.0 + 8.5;
    e->y = (mech->wall_row + 1) * 32.0 + 8.5;
    e->w = 16;
    e->h = 16;
    out->mech_placed = true;
    return true;
}
