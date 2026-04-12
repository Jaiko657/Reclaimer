#include "extraction_portal.h"

#include "../05_entities/internal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ROOM_FLOOR_GID 72
#define PORTAL_EDGE_GID 70
#define PORTAL_GLOW_GID 107

#define PORTAL_TOP_LEFT 382
#define PORTAL_TOP_INNER_LEFT 383
#define PORTAL_TOP_INNER_RIGHT 384
#define PORTAL_TOP_RIGHT 385
#define PORTAL_SIDE_CONNECTED_TOP_LEFT 419
#define PORTAL_SIDE_CONNECTED_TOP_RIGHT 422

#define PREFAB_PORTAL_RETURN "../prefabs/extraction_zone.ent"
#define PREFAB_PLAYER "../prefabs/player.ent"
#define PREFAB_TARDAS "../prefabs/tardas.ent"
#define PREFAB_DOOR "../prefabs/door.ent"

typedef struct {
    int col;
    int row;
    int section_index;
    int start_room_id;
    bool needs_expansion;
} PortalPlacement;

static int idx_for(const Dungeon *d, int x, int y) {
    return y * d->grid.width + x;
}

static bool is_start_room_id(const Areas *areas, int room_id) {
    if (!areas || room_id < 0) return false;
    if (!areas->room_meta || room_id >= areas->room_meta_count) return room_id == 0;
    return areas->room_meta[room_id].area_type == AREA_TYPE_START;
}

static bool door_touches_start_room(const Areas *areas, const DoorAreaRect *door) {
    return is_start_room_id(areas, door->room_a) || is_start_room_id(areas, door->room_b);
}

static bool col_is_blocked(const int *blocked, int count, int col) {
    for (int i = 0; i < count; ++i) {
        if (blocked[i] == col) return true;
    }
    return false;
}

static void add_blocked_col(int *blocked, int *count, int cap, int col) {
    if (*count >= cap) return;
    if (col_is_blocked(blocked, *count, col)) return;
    blocked[(*count)++] = col;
}

static bool span_is_clear(const int *blocked, int blocked_count, int left) {
    for (int c = left; c < left + 4; ++c) {
        if (col_is_blocked(blocked, blocked_count, c)) return false;
    }
    return true;
}

static bool find_portal_placement(const Dungeon *d, const Areas *areas, PortalPlacement *out) {
    if (!d || !areas || !areas->rooms || areas->room_count <= 0 || !out) return false;

    bool has_start_rect = false;
    int max_south_row = -1;
    for (int i = 0; i < areas->room_count; ++i) {
        const RoomAreaRect *r = &areas->rooms[i];
        if (!is_start_room_id(areas, r->room_id)) continue;
        has_start_rect = true;
        int south = r->y + r->h;
        if (south > max_south_row) max_south_row = south;
    }
    if (!has_start_rect) return false;

    int section_index = -1;
    for (int i = 0; i < areas->room_count; ++i) {
        const RoomAreaRect *r = &areas->rooms[i];
        if (!is_start_room_id(areas, r->room_id)) continue;
        if (r->y + r->h != max_south_row) continue;
        if (section_index < 0 ||
            r->w > areas->rooms[section_index].w ||
            (r->w == areas->rooms[section_index].w && r->x < areas->rooms[section_index].x)) {
            section_index = i;
        }
    }
    if (section_index < 0) return false;

    const RoomAreaRect *section = &areas->rooms[section_index];
    if (section->w < 4) return false;

    int portal_row = section->y + section->h;
    int max_blocked = areas->door_count * 4 + 8;
    if (max_blocked < 16) max_blocked = 16;
    int *blocked = (int *)malloc(sizeof(int) * (size_t)max_blocked);
    if (!blocked) return false;
    int blocked_count = 0;

    for (int i = 0; i < areas->door_count; ++i) {
        const DoorAreaRect *door = &areas->doors[i];
        if (!door_touches_start_room(areas, door)) continue;
        if (door->y != portal_row - 1 && door->y != portal_row) continue;
        int door_w = door->w > 0 ? door->w : 1;
        for (int c = door->x; c < door->x + door_w; ++c) {
            add_blocked_col(blocked, &blocked_count, max_blocked, c);
        }
    }

    int section_left = section->x;
    int section_right = section->x + section->w - 1;
    if (section->w > 4) {
        add_blocked_col(blocked, &blocked_count, max_blocked, section_left);
        add_blocked_col(blocked, &blocked_count, max_blocked, section_right);
    }

    int ideal_left = section->x + (section->w - 4) / 2;
    int max_left_offset = ideal_left - section_left;
    if (max_left_offset < 0) max_left_offset = -max_left_offset;
    int right_offset = section_right - 3 - ideal_left;
    if (right_offset < 0) right_offset = -right_offset;
    int max_offset = max_left_offset > right_offset ? max_left_offset : right_offset;

    int found_col = -1;
    for (int step = 0; step <= max_offset && found_col < 0; ++step) {
        int offsets[2] = { step, -step };
        int tries = step == 0 ? 1 : 2;
        for (int oi = 0; oi < tries; ++oi) {
            int left = ideal_left + offsets[oi];
            int right = left + 3;
            if (left < section_left || right > section_right) continue;
            if (!span_is_clear(blocked, blocked_count, left)) continue;
            found_col = left;
            break;
        }
    }

    free(blocked);
    if (found_col < 0) return false;

    out->col = found_col;
    out->row = portal_row;
    out->section_index = section_index;
    out->start_room_id = section->room_id;
    out->needs_expansion = portal_row + 2 >= d->grid.height;
    return true;
}

static bool grow_int_layer(int **layer, int old_len, int add_len) {
    if (!layer || !*layer) return true;
    int *grown = (int *)realloc(*layer, sizeof(int) * (size_t)(old_len + add_len));
    if (!grown) return false;
    memset(grown + old_len, 0, sizeof(int) * (size_t)add_len);
    *layer = grown;
    return true;
}

static bool expand_map_height(Dungeon *d, Placement *placement, int extra_rows) {
    if (!d || extra_rows <= 0) return true;
    int w = d->grid.width;
    int old_h = d->grid.height;
    int old_len = w * old_h;
    int add_len = w * extra_rows;

    uint8_t *cells = (uint8_t *)realloc(d->grid.cells, sizeof(uint8_t) * (size_t)(old_len + add_len));
    if (!cells) return false;
    memset(cells + old_len, 0, sizeof(uint8_t) * (size_t)add_len);
    d->grid.cells = cells;

    if (!grow_int_layer(&d->tiled_background, old_len, add_len)) return false;
    if (!grow_int_layer(&d->tiled_walls, old_len, add_len)) return false;
    if (placement) {
        if (!grow_int_layer(&placement->mech_trim, old_len, add_len)) return false;
        if (!grow_int_layer(&placement->mech_containers, old_len, add_len)) return false;
    }

    d->grid.height += extra_rows;
    return true;
}

static int wall_at(const Dungeon *d, int x, int y) {
    if (!d || !d->tiled_walls || x < 0 || y < 0 || x >= d->grid.width || y >= d->grid.height) return 0;
    return d->tiled_walls[idx_for(d, x, y)];
}

static void set_bg(Dungeon *d, int x, int y, int gid) {
    if (!d || !d->tiled_background || x < 0 || y < 0 || x >= d->grid.width || y >= d->grid.height) return;
    d->tiled_background[idx_for(d, x, y)] = gid;
}

static PlacedEntity *portal_push_entity(Placement *placement) {
    if (!placement) return NULL;
    if (placement->entity_count == placement->entity_cap) {
        int cap = placement->entity_cap ? placement->entity_cap * 2 : 16;
        PlacedEntity *entities = (PlacedEntity *)realloc(
            placement->entities,
            sizeof(PlacedEntity) * (size_t)cap
        );
        if (!entities) return NULL;
        placement->entities = entities;
        placement->entity_cap = cap;
    }
    PlacedEntity *e = &placement->entities[placement->entity_count++];
    memset(e, 0, sizeof(*e));
    return e;
}

static bool portal_reserve_entities(Placement *placement, int needed) {
    if (!placement || needed <= 0) return false;
    int required = placement->entity_count + needed;
    if (required <= placement->entity_cap) return true;
    int cap = placement->entity_cap ? placement->entity_cap : 16;
    while (cap < required) cap *= 2;
    PlacedEntity *entities = (PlacedEntity *)realloc(
        placement->entities,
        sizeof(PlacedEntity) * (size_t)cap
    );
    if (!entities) return false;
    placement->entities = entities;
    placement->entity_cap = cap;
    return true;
}

static void copy_str(char *dst, size_t cap, const char *src) {
    if (!dst || cap == 0) return;
    size_t n = strlen(src);
    if (n >= cap) n = cap - 1;
    memcpy(dst, src, n);
    dst[n] = '\0';
}

static void remove_existing_player(Placement *placement) {
    if (!placement || !placement->entities) return;
    int write = 0;
    for (int read = 0; read < placement->entity_count; ++read) {
        if (strcmp(placement->entities[read].name, "player") == 0) continue;
        if (write != read) placement->entities[write] = placement->entities[read];
        write++;
    }
    placement->entity_count = write;
}

static bool emit_portal_entities(Placement *placement, const PortalPlacement *p) {
    if (!placement || !p) return false;
    remove_existing_player(placement);

    double spawn_x = (double)((p->col + 1) * 32 + 8);
    double spawn_y = (double)((p->row - 1) * 32 + 12);

    if (!portal_reserve_entities(placement, 4)) return false;
    PlacedEntity *portal = portal_push_entity(placement);
    PlacedEntity *door   = portal_push_entity(placement);
    PlacedEntity *player = portal_push_entity(placement);
    PlacedEntity *tardas = portal_push_entity(placement);
    if (!portal || !door || !player || !tardas) return false;

    copy_str(portal->name, sizeof(portal->name), "extraction_zone");
    copy_str(portal->prefab, sizeof(portal->prefab), PREFAB_PORTAL_RETURN);
    portal->x = (double)((p->col + 1) * 32);
    portal->y = (double)((p->row + 1) * 32);
    portal->w = 64;
    portal->h = 32;

    /* Locked extraction door, one tile north of the zone, covering the two
       inner tiles of the portal arch. door_tiles must list the (col,row) of
       every tile cell the door overlays so the door system can animate them. */
    copy_str(door->name, sizeof(door->name), "extraction_door");
    copy_str(door->prefab, sizeof(door->prefab), PREFAB_DOOR);
    door->x = (double)((p->col + 1) * 32);
    door->y = (double)(p->row * 32);
    door->w = 64;
    door->h = 32;

    char door_tiles_buf[32];
    snprintf(door_tiles_buf, sizeof(door_tiles_buf), "%d,%d;%d,%d",
             p->col + 1, p->row, p->col + 2, p->row);
    entity_add_prop_string(door, "animationtype", "proximity-door");
    entity_add_prop_string(door, "door_tiles", door_tiles_buf);
    entity_add_prop_string(door, "locked", "true");
    entity_add_prop_int(door, "proximity_radius", 8);

    copy_str(player->name, sizeof(player->name), "player");
    copy_str(player->prefab, sizeof(player->prefab), PREFAB_PLAYER);
    player->x = spawn_x;
    player->y = spawn_y;
    player->w = 16;
    player->h = 16;

    copy_str(tardas->name, sizeof(tardas->name), "tardas");
    copy_str(tardas->prefab, sizeof(tardas->prefab), PREFAB_TARDAS);
    tardas->x = spawn_x + 24.0;
    tardas->y = spawn_y + 3.0;
    tardas->w = 30;
    tardas->h = 14;

    placement->player_placed = true;
    return true;
}

static void add_entrance_arch(Dungeon *d, const Placement *placement) {
    if (!d || !placement || !placement->mech_trim || !d->tiled_background) return;
    int w = d->grid.width;
    int h = d->grid.height;
    int len = w * h;
    for (int i = 0; i < len; ++i) {
        if (placement->mech_trim[i] != 463) continue;
        int mech_col = i % w;
        int mech_row = i / w;
        int arch_row = mech_row + 1;
        if (mech_col + 2 >= w || arch_row >= h) return;
        d->tiled_background[idx_for(d, mech_col, arch_row)] = PORTAL_EDGE_GID;
        d->tiled_background[idx_for(d, mech_col + 1, arch_row)] = PORTAL_GLOW_GID;
        d->tiled_background[idx_for(d, mech_col + 2, arch_row)] = PORTAL_EDGE_GID;
        return;
    }
}

bool add_extraction_portal(Dungeon *d, Areas *areas, Placement *placement,
                           ExtractionPortalResult *out) {
    if (out) memset(out, 0, sizeof(*out));
    if (!d || !areas || !placement || !d->tiled_background || !d->tiled_walls) return false;

    PortalPlacement p;
    if (!find_portal_placement(d, areas, &p)) return false;

    if (p.needs_expansion && !expand_map_height(d, placement, 2)) return false;

    int top_row[4] = {
        PORTAL_TOP_LEFT,
        PORTAL_TOP_INNER_LEFT,
        PORTAL_TOP_INNER_RIGHT,
        PORTAL_TOP_RIGHT,
    };
    if (wall_at(d, p.col - 1, p.row) != 0) top_row[0] = PORTAL_SIDE_CONNECTED_TOP_LEFT;
    if (wall_at(d, p.col + 4, p.row) != 0) top_row[3] = PORTAL_SIDE_CONNECTED_TOP_RIGHT;

    const int mid_row[4] = { 84, 332, 333, 76 };
    const int bot_row[4] = { 46, 6, 6, 40 };
    const int *rows[3] = { top_row, mid_row, bot_row };

    for (int dy = 0; dy < 3; ++dy) {
        int y = p.row + dy;
        if (y >= d->grid.height) continue;
        for (int dx = 0; dx < 4; ++dx) {
            d->tiled_walls[idx_for(d, p.col + dx, y)] = rows[dy][dx];
        }
    }

    set_bg(d, p.col, p.row - 1, PORTAL_EDGE_GID);
    set_bg(d, p.col + 3, p.row - 1, PORTAL_EDGE_GID);
    for (int dy = 0; dy < 3; ++dy) {
        int y = p.row + dy;
        if (y >= d->grid.height) continue;
        set_bg(d, p.col, y, dy == 0 ? PORTAL_EDGE_GID : 0);
        set_bg(d, p.col + 1, y, ROOM_FLOOR_GID);
        set_bg(d, p.col + 2, y, ROOM_FLOOR_GID);
        set_bg(d, p.col + 3, y, dy == 0 ? PORTAL_EDGE_GID : 0);
    }

    for (int y = p.row; y <= p.row + 1 && y < d->grid.height; ++y) {
        for (int dx = 0; dx < 4; ++dx) {
            grid_set(&d->grid, p.col + dx, y, CELL_ROOM);
        }
    }

    if (p.section_index >= 0 && p.section_index < areas->room_count) {
        areas->rooms[p.section_index].h += 2;
    }

    add_entrance_arch(d, placement);
    if (!emit_portal_entities(placement, &p)) return false;

    if (out) {
        out->portal_col = p.col;
        out->portal_row = p.row;
        out->expanded = p.needs_expansion;
    }
    return true;
}
