// Security-system placement. Once the mech alcove is chosen, walk outward
// through the room adjacency graph (BFS) and drop the security system onto
// the first room whose north-wall runs offer a free 2-wide slot

#include "internal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { int row, col_start, room_id; } SecCand;

static int cmp_sec_cand(const void *va, const void *vb, void *userdata) {
    const SecCand *a = (const SecCand *)va;
    const SecCand *b = (const SecCand *)vb;
    const MechSpot *m = (const MechSpot *)userdata;
    double a_dx = (a->col_start + 0.5) - (m->wall_col_start + 1.5);
    double a_dy = a->row - m->wall_row;
    double b_dx = (b->col_start + 0.5) - (m->wall_col_start + 1.5);
    double b_dy = b->row - m->wall_row;
    double da = a_dx * a_dx + a_dy * a_dy;
    double db = b_dx * b_dx + b_dy * b_dy;
    if (da < db) return -1;
    if (da > db) return 1;
    return 0;
}

// qsort_r signature differs between glibc and musl/BSD. We avoid it by doing
// a small insertion sort — security candidate lists per room are tiny.
static void sort_sec_cands(SecCand *arr, int n, const MechSpot *m) {
    for (int i = 1; i < n; ++i) {
        SecCand k = arr[i];
        int j = i - 1;
        while (j >= 0 && cmp_sec_cand(&arr[j], &k, (void *)m) > 0) {
            arr[j + 1] = arr[j];
            --j;
        }
        arr[j + 1] = k;
    }
}

bool place_emit_security(const PlaceCtx *ctx, const MechSpot *mech,
                         BlockedCells *blocked, const char *mech_name,
                         Placement *out, char *out_name, size_t name_cap) {
    PlaceWallRun *runs = NULL;
    int run_count = place_find_north_wall_runs(ctx, blocked, &runs);
    if (run_count == 0) { free(runs); return false; }

    // 2-wide offset of every run of length >= 2.
    int rc = ctx->room_count > 0 ? ctx->room_count : 1;
    int *by_room_count = (int *)calloc((size_t)rc, sizeof(int));
    int *by_room_off = (int *)calloc((size_t)rc + 1, sizeof(int));
    if (!by_room_count || !by_room_off) { free(runs); free(by_room_count); free(by_room_off); return false; }

    int total = 0;
    for (int i = 0; i < run_count; ++i) {
        const PlaceWallRun *run = &runs[i];
        if (run->length < 2) continue;
        int offs = run->length - 2 + 1;
        if (run->room_id >= 0 && run->room_id < rc) by_room_count[run->room_id] += offs;
        total += offs;
    }
    if (total == 0) { free(runs); free(by_room_count); free(by_room_off); return false; }

    for (int i = 0; i < rc; ++i) by_room_off[i + 1] = by_room_off[i] + by_room_count[i];
    SecCand *flat = (SecCand *)malloc(sizeof(SecCand) * (size_t)total);
    int *cursor = (int *)calloc((size_t)rc, sizeof(int));
    if (!flat || !cursor) { free(runs); free(by_room_count); free(by_room_off); free(flat); free(cursor); return false; }

    for (int i = 0; i < run_count; ++i) {
        const PlaceWallRun *run = &runs[i];
        if (run->length < 2) continue;
        int room = run->room_id;
        if (room < 0 || room >= rc) continue;
        for (int off = 0; off + 2 <= run->length; ++off) {
            int slot = by_room_off[room] + cursor[room]++;
            flat[slot].row = run->row;
            flat[slot].col_start = run->col_start + off;
            flat[slot].room_id = room;
        }
    }
    free(cursor);
    free(runs);

    // BFS from the mech's room over the room-neighbour graph. Visit order
    // determines which room wins — first room with any usable run.
    unsigned char *visited = (unsigned char *)calloc((size_t)rc, 1);
    int *queue = (int *)malloc(sizeof(int) * (size_t)rc);
    if (!visited || !queue) { free(flat); free(by_room_count); free(by_room_off); free(visited); free(queue); return false; }
    int head = 0, tail = 0;
    if (mech->room_id >= 0 && mech->room_id < rc) {
        visited[mech->room_id] = 1;
        queue[tail++] = mech->room_id;
    }

    int found_room = -1;
    SecCand winner = { 0 };
    while (head < tail) {
        int rid = queue[head++];
        if (by_room_count[rid] > 0) {
            int start = by_room_off[rid];
            int n = by_room_count[rid];
            sort_sec_cands(&flat[start], n, mech);
            // Pick first non-blocked candidate (both wall cells must be free).
            for (int k = 0; k < n; ++k) {
                SecCand *c = &flat[start + k];
                int i0 = c->row * ctx->w + c->col_start;
                int i1 = c->row * ctx->w + c->col_start + 1;
                if (blocked_has(blocked, i0) || blocked_has(blocked, i1)) continue;
                winner = *c;
                found_room = rid;
                break;
            }
            if (found_room >= 0) break;
        }
        int off = ctx->neighbor_offset[rid];
        int cnt = ctx->neighbor_count[rid];
        for (int n = 0; n < cnt; ++n) {
            int nb = ctx->neighbor_data[off + n];
            if (nb < 0 || nb >= rc || visited[nb]) continue;
            visited[nb] = 1;
            queue[tail++] = nb;
        }
    }

    free(flat);
    free(by_room_count);
    free(by_room_off);
    free(visited);
    free(queue);

    if (found_room < 0) return false;

    int i0 = winner.row * ctx->w + winner.col_start;
    int i1 = winner.row * ctx->w + winner.col_start + 1;
    blocked_add(blocked, i0);
    blocked_add(blocked, i1);

    snprintf(out_name, name_cap, "security_system_room_%d", found_room);

    PlacedEntity *e = placement_push_entity(out);
    if (!e) return false;
    snprintf(e->name, sizeof(e->name), "%s", out_name);
    snprintf(e->prefab, sizeof(e->prefab), "%s", PREFAB_SECURITY_SYSTEM);
    e->x = winner.col_start * 32.0 + 16.5;
    e->y = winner.row * 32.0 + 24.0;
    e->w = 32;
    e->h = 16;
    entity_add_prop_string(e, "report_forwarding_entity", mech_name);
    out->security_placed = true;
    return true;
}
