#pragma once

#include <stdbool.h>
#include "engine/world/world_map.h"

#define WORLD_AREAS_MAX_ROOMS     32
#define WORLD_AREAS_MAX_RECTS     64
#define WORLD_AREAS_MAX_DOORS     64
#define WORLD_AREAS_MAX_NEIGHBORS  8

typedef struct {
    float x, y, w, h;
} area_rect_t;

typedef struct {
    int         id;
    area_rect_t rects[WORLD_AREAS_MAX_RECTS];
    int         rect_count;
    float       bounds_x, bounds_y, bounds_w, bounds_h;
    int         neighbors[WORLD_AREAS_MAX_NEIGHBORS];
    int         neighbor_count;
} area_room_t;

typedef struct {
    int   room_a;
    int   room_b;
    float rect_x, rect_y, rect_w, rect_h;
} area_door_t;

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

// Returns the room_id at the given world-pixel position, or -1 if outside all rooms.
int  world_areas_room_at_point(float wx, float wy);
// Returns the room_id at the given tile coordinate, or -1 if outside all rooms.
int  world_areas_room_at_tile(int tx, int ty);
// Like world_areas_room_at_tile but falls back to cardinal neighbours (up to 2 tiles).
// Use this for render visibility checks so wall tiles inherit their adjacent room.
int  world_areas_nearest_room(int tx, int ty);

// Returns the door the world-pixel point (wx, wy) falls inside, or NULL if none.
const area_door_t *world_areas_door_at_point(float wx, float wy);

// BFS hop count between two rooms. Returns -1 if unreachable.
int  world_areas_distance(int room_a, int room_b);
bool world_areas_reachable(int room_a, int room_b, int max_hops);
