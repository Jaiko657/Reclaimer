#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "engine/world/world_map.h"

#define WORLD_AREAS_MAX_ROOMS     32
#define WORLD_AREAS_MAX_RECTS     64
#define WORLD_AREAS_MAX_DOORS     64
#define WORLD_AREAS_MAX_NEIGHBORS  8

typedef int32_t room_id_t;
#define ROOM_ID_INVALID ((room_id_t)-1)

/* Classification from world_areas_room_at_point(..., out_room). */
typedef enum {
    WORLD_AREAS_POINT_NOT_READY = 0,
    WORLD_AREAS_POINT_IN_ROOM,
    WORLD_AREAS_POINT_IN_DOOR,
    WORLD_AREAS_POINT_OUTSIDE,
} world_areas_point_kind_t;

const char* world_areas_point_kind_str(world_areas_point_kind_t k);

/* For nav room-mask (ecs_nav_intent): authored room or tile-grid room id; door/outside → -1
 * so those cells behave like unlabeled for scoped walk. */
int world_areas_room_id_for_nav_walk(float wx, float wy);

/* Same classification as nav probe (L-click with nav probe tool): at_point kind, rect room id,
 * and nav_walk_id (room id used by scoped A* room filter; -1 if not IN_ROOM). */
void world_areas_debug_log_point(const char* tag, float wx, float wy);

/* True if cell_room is walkable under room-scoped A*: primary room, optional exit neighbor,
 * unlabeled (-1), or any room that shares a door with primary (composite-room corridors often
 * pick up a neighbor id from grid / overlap ordering). */
bool world_areas_nav_scoped_room_allows(int nav_room_id, int exit_room_id, int cell_room);

typedef struct {
    float x, y, w, h;
} area_rect_t;

typedef enum {
    AREA_ROOM_TYPE_UNKNOWN = 0,
    AREA_ROOM_TYPE_START,
    AREA_ROOM_TYPE_JUNCTION,
    AREA_ROOM_TYPE_CORRIDOR,
    AREA_ROOM_TYPE_DEADEND,
} area_room_type_t;

typedef enum {
    AREA_ROOM_COLOR_UNKNOWN = 0,
    AREA_ROOM_COLOR_BLUE,
    AREA_ROOM_COLOR_ORANGE,
    AREA_ROOM_COLOR_RED,
} area_room_color_t;

typedef struct {
    area_room_type_t  type;
    area_room_color_t color;
    int               distance_from_start; // -1 if unset in authored data
    int               door_count;          // -1 if unset in authored data
    float             importance;          // 0 when unset
    bool              has_authored_meta;
} area_room_meta_t;

typedef struct {
    room_id_t   id;
    area_rect_t rects[WORLD_AREAS_MAX_RECTS];
    int         rect_count;
    float       bounds_x, bounds_y, bounds_w, bounds_h;
    room_id_t   neighbors[WORLD_AREAS_MAX_NEIGHBORS];
    int         neighbor_count;
    area_room_meta_t meta;
} area_room_t;

typedef struct {
    room_id_t room_a;
    room_id_t room_b;
    float rect_x, rect_y, rect_w, rect_h;
} area_door_t;

/* Area union: either a room or a door threshold. Used for sight, AI queries,
   and coarse “where in the map graph” without an optional point. */
typedef enum {
    LOCATION_AREA_TYPE_ROOM = 0,
    LOCATION_AREA_TYPE_DOOR = 1,
} location_area_type_t;

typedef struct {
    location_area_type_t type;
    room_id_t room_id; /* LOCATION_AREA_TYPE_ROOM */
} location_area_room_t;

typedef struct {
    location_area_type_t type;
    room_id_t room_a;
    room_id_t room_b; /* LOCATION_AREA_TYPE_DOOR */
} location_area_door_t;

typedef union {
    location_area_type_t type;
    location_area_room_t room;
    location_area_door_t door;
} location_area_t;

typedef struct {
    area_room_t rooms[WORLD_AREAS_MAX_ROOMS];
    int         room_count;
    area_door_t doors[WORLD_AREAS_MAX_DOORS];
    int         door_count;
    int        *room_grid;   // [grid_h * grid_w], room_id per tile or -1
    int         grid_w;
    int         grid_h;
    int         tile_w;
    int         tile_h;
} world_areas_t;

bool                  world_areas_load(const world_map_t *map);
void                  world_areas_shutdown(void);
bool                  world_areas_ready(void);
const world_areas_t  *world_areas_get(void);
const area_room_t    *world_areas_room_by_id(room_id_t room_id);
bool                  world_areas_room_meta(room_id_t room_id, area_room_meta_t* out_meta);
const char           *world_areas_room_type_str(area_room_type_t t);
const char           *world_areas_room_color_str(area_room_color_t c);

/* Sets *out_room for IN_ROOM (room rects or exact tile grid cell). IN_DOOR / OUTSIDE / NOT_READY
 * → ROOM_ID_INVALID. out_room may be NULL (classification only). */
world_areas_point_kind_t world_areas_room_at_point(float wx, float wy, room_id_t* out_room);
// Center of the room's bounding box in world pixels (for nav goals without explicit coords).
bool world_areas_room_center(room_id_t room_id, float* out_x, float* out_y);
// Random world-pixel point inside one of the room's authored rects, inset from edges when possible.
bool world_areas_room_random_point(room_id_t room_id, uint32_t* rng_state, float inset, float* out_x, float* out_y);
// Returns the room_id at the given tile coordinate, or -1 if outside all rooms.
room_id_t world_areas_room_at_tile(int tx, int ty);

// Returns the door the world-pixel point (wx, wy) falls inside, or NULL if none.
const area_door_t *world_areas_door_at_point(float wx, float wy);

// BFS hop count between two rooms. Returns -1 if unreachable.
int  world_areas_distance(room_id_t room_a, room_id_t room_b);
bool world_areas_reachable(room_id_t room_a, room_id_t room_b, int max_hops);

/* Returns area (room or door) at world point, or LOCATION_AREA_TYPE_ROOM with
   room_id ROOM_ID_INVALID if point is outside ready areas. */
location_area_t world_areas_location_at_point(float wx, float wy);
