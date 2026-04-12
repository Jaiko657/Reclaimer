// Phase 04 / decorations — floor-layer decorations on top of the plain
// room/hall tiles: acid-danger corridor pattern, and reward-deadend fills.

#include <stdlib.h>

#include "internal.h"

// Pattern: two ceiling corner tiles (71) one row above the room, then
// interior rows with alternating side tiles (108/109) and bridge fill (74).
static void apply_acid_danger_pattern(int *background, int w, int h, const RoomAreaRect *room) {
    int rx_start = room->x;
    int ry_start = room->y;
    int room_w = room->w;
    int room_h = room->h;

    int ceiling_y = ry_start - 1;
    if (ceiling_y >= 0) {
        int center_start = room_w / 2 - 1;
        int center_end   = room_w / 2;
        for (int rx = 0; rx < room_w; rx++) {
            if (rx == center_start || rx == center_end) {
                int gx = rx_start + rx;
                if (gx >= 0 && gx < w)
                    background[ceiling_y * w + gx] = 71;
            }
        }
    }

    for (int ry = 0; ry < room_h; ry++) {
        int side_gid = (ry % 2 == 0) ? 108 : 109;
        for (int rx = 0; rx < room_w; rx++) {
            int gx = rx_start + rx;
            int gy = ry_start + ry;
            if (gx < 0 || gx >= w || gy < 0 || gy >= h) continue;
            if (rx == 0 || rx == room_w - 1)
                background[gy * w + gx] = side_gid;
            else
                background[gy * w + gx] = 74;
        }
    }
}

static void fill_room_area(int *background, int w, int h, const RoomAreaRect *room, int gid) {
    for (int ry = 0; ry < room->h; ry++) {
        for (int rx = 0; rx < room->w; rx++) {
            int gx = room->x + rx;
            int gy = room->y + ry;
            if (gx >= 0 && gx < w && gy >= 0 && gy < h)
                background[gy * w + gx] = gid;
        }
    }
}

// Only red corridor rooms composed of a single area rect, with width 4-5 and
// height >= 3, qualify for acid decoration.
void tiled_apply_acid_danger_rooms(int *background, int w, int h, const Areas *areas) {
    if (!areas || !areas->rooms || !areas->room_meta) return;

    int max_id = areas->room_meta_count;
    int *area_count = (int *)calloc((size_t)max_id, sizeof(int));
    if (!area_count) return;

    for (int i = 0; i < areas->room_count; i++) {
        int id = areas->rooms[i].room_id;
        if (id >= 0 && id < max_id)
            area_count[id]++;
    }

    for (int i = 0; i < areas->room_count; i++) {
        const RoomAreaRect *room = &areas->rooms[i];
        int id = room->room_id;
        if (id < 0 || id >= max_id) continue;

        const RoomMeta *meta = &areas->room_meta[id];
        if (meta->area_type != AREA_TYPE_CORRIDOR) continue;
        if (meta->color != ROOM_COLOR_RED) continue;
        if (area_count[id] != 1) continue;
        if (room->w < 4 || room->w > 5 || room->h < 3) continue;

        apply_acid_danger_pattern(background, w, h, room);
    }

    free(area_count);
}

// Deadend rooms attached only to a red corridor get filled with GID 70.
void tiled_apply_reward_deadend(int *background, int w, int h, const Areas *areas) {
    if (!areas || !areas->rooms || !areas->doors || !areas->room_meta) return;

    int max_id = areas->room_meta_count;

    for (int i = 0; i < areas->room_count; i++) {
        const RoomAreaRect *room = &areas->rooms[i];
        int id = room->room_id;
        if (id < 0 || id >= max_id) continue;

        const RoomMeta *meta = &areas->room_meta[id];
        if (meta->area_type != AREA_TYPE_DEADEND) continue;

        int connected_id = -1;
        for (int di = 0; di < areas->door_count; di++) {
            const DoorAreaRect *door = &areas->doors[di];
            if (door->room_a == id) { connected_id = door->room_b; break; }
            if (door->room_b == id) { connected_id = door->room_a; break; }
        }

        if (connected_id < 0 || connected_id >= max_id) continue;

        const RoomMeta *connected_meta = &areas->room_meta[connected_id];
        if (connected_meta->area_type != AREA_TYPE_CORRIDOR) continue;
        if (connected_meta->color != ROOM_COLOR_RED) continue;

        fill_room_area(background, w, h, room, 70);
    }
}
