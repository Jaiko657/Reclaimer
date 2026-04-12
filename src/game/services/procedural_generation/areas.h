#ifndef AREAS_H
#define AREAS_H

#include "dungeon.h"

typedef struct {
    int x, y, w, h;
    int room_id;
} RoomAreaRect;

typedef struct {
    int x, y, w, h;
    int room_a, room_b;
} DoorAreaRect;

// Per-room metadata.
typedef enum {
    AREA_TYPE_START,
    AREA_TYPE_DEADEND,
    AREA_TYPE_CORRIDOR,
    AREA_TYPE_JUNCTION
} AreaType;

typedef enum {
    ROOM_COLOR_BLUE,
    ROOM_COLOR_RED,
    ROOM_COLOR_ORANGE
} RoomColor;

typedef struct {
    int distance_from_start;  // BFS from room 0; -1 if unreachable
    double importance;       // Betweenness centrality
    AreaType area_type;      // start (room 0), deadend (1 door), corridor (2), junction (3+)
    int door_count;          // Number of adjacent rooms (doors)
    RoomColor color;         // Blue/Red/Orange by distance_from_start % 3
} RoomMeta;

typedef struct {
    RoomAreaRect *rooms;
    int room_count;
    DoorAreaRect *doors;
    int door_count;
    RoomMeta *room_meta;     // [0 .. room_meta_count), indexed by room_id
    int room_meta_count;     // max(room_id)+1 over rooms and doors
} Areas;

// Compute logical Areas (rooms + doors) from the final dungeon grid.
Areas compute_areas_for_dungeon(const Dungeon *d);

// Fill areas->room_meta (allocates room_meta; caller must free areas->room_meta when done).
// Call after compute_areas_for_dungeon.
void compute_room_metadata(Areas *areas);

// Helper: get color name for TMX/export ("Blue", "Red", "Orange").
const char *room_color_name(RoomColor c);

// Helper: get area type name for display ("start", "deadend", "corridor", "junction").
const char *area_type_name(AreaType t);

#endif // AREAS_H

