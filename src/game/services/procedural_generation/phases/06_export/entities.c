// Phase 06 / entities — build the <objectgroup name="entities"> XML:
// door entities (with semantic names `door_entity_A_B-a`) and acid-corridor
// emitter entities. Kept in its own TU so the decoration_mech_trim /
// containers entity ports (c_mech_layers_tmx to-do) can live alongside.

#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#include "internal.h"

const RoomAreaRect **export_collect_acid_rooms(const Areas *areas, int *out_count) {
    *out_count = 0;
    if (!areas || !areas->room_meta || areas->room_meta_count <= 0) return NULL;

    // Precompute how many separate area-rects each room_id claims; only rooms
    // that are a single rect qualify.
    int *area_count = (int *)calloc((size_t)areas->room_meta_count, sizeof(int));
    if (!area_count) return NULL;
    for (int i = 0; i < areas->room_count; i++) {
        int id = areas->rooms[i].room_id;
        if (id >= 0 && id < areas->room_meta_count)
            area_count[id]++;
    }

    int acid_room_count = 0;
    for (int i = 0; i < areas->room_count; i++) {
        const RoomAreaRect *r = &areas->rooms[i];
        int id = r->room_id;
        if (id < 0 || id >= areas->room_meta_count) continue;
        const RoomMeta *m = &areas->room_meta[id];
        if (m->area_type != AREA_TYPE_CORRIDOR || m->color != ROOM_COLOR_RED) continue;
        if (area_count[id] != 1) continue;
        if (r->w < 4 || r->w > 5 || r->h < 3) continue;
        acid_room_count++;
    }

    const RoomAreaRect **acid_rooms = NULL;
    if (acid_room_count > 0) {
        acid_rooms = (const RoomAreaRect **)malloc((size_t)acid_room_count * sizeof(RoomAreaRect *));
        if (acid_rooms) {
            int idx = 0;
            for (int i = 0; i < areas->room_count; i++) {
                const RoomAreaRect *r = &areas->rooms[i];
                int id = r->room_id;
                if (id < 0 || id >= areas->room_meta_count) continue;
                const RoomMeta *m = &areas->room_meta[id];
                if (m->area_type != AREA_TYPE_CORRIDOR || m->color != ROOM_COLOR_RED) continue;
                if (area_count[id] != 1) continue;
                if (r->w < 4 || r->w > 5 || r->h < 3) continue;
                acid_rooms[idx++] = r;
            }
        }
    }
    free(area_count);
    *out_count = acid_room_count;
    return acid_rooms;
}

char *export_build_entities_xml(const Areas *areas, const DungeonConfig *cfg,
                                const RoomAreaRect **acid_rooms, int acid_room_count,
                                int *next_object_id, size_t *out_len) {
    *out_len = 0;
    int add_door_entities = cfg && cfg->add_doors;
    int hasAreas = areas && (areas->room_count > 0 || areas->door_count > 0);

    size_t entCap = 4096;
    size_t entLen = 0;
    char *entitiesXml = (char *)malloc(entCap);
    if (!entitiesXml) return NULL;
    entitiesXml[0] = '\0';

    // --- Door entities ---
    if (add_door_entities && hasAreas && areas->door_count > 0) {
        // First pass: for each door, count how many earlier doors share the
        // same (room_a, room_b) pair. That index becomes the 'a'..'z' suffix
        // on the door's semantic name, so the engine can distinguish multiple
        // doors between the same two rooms.
        int *door_letter_index_by_position = (int *)calloc((size_t)areas->door_count, sizeof(int));
        if (!door_letter_index_by_position) {
            free(entitiesXml);
            return NULL;
        }

        for (int current_door_position = 0; current_door_position < areas->door_count; ++current_door_position) {
            const DoorAreaRect *current_door_rectangle = &areas->doors[current_door_position];
            int letter_index_for_current_door = 0;
            for (int previous_door_position = 0; previous_door_position < current_door_position; ++previous_door_position) {
                const DoorAreaRect *previous_door_rectangle = &areas->doors[previous_door_position];
                if (previous_door_rectangle->room_a == current_door_rectangle->room_a &&
                    previous_door_rectangle->room_b == current_door_rectangle->room_b) {
                    letter_index_for_current_door++;
                }
            }
            door_letter_index_by_position[current_door_position] = letter_index_for_current_door;
        }

        for (int door_iteration_index = 0; door_iteration_index < areas->door_count; ++door_iteration_index) {
            const DoorAreaRect *door_rectangle = &areas->doors[door_iteration_index];
            int door_width = door_rectangle->w > 0 ? door_rectangle->w : 1;
            int door_height = door_rectangle->h > 0 ? door_rectangle->h : 1;
            int entity_object_id = (*next_object_id)++;
            int entity_x_position = door_rectangle->x * 32;
            int entity_y_position = door_rectangle->y * 32;
            int entity_width = door_width * 32;
            int entity_height = door_height * 32;

            char door_tiles_string[64];
            int door_tiles_length = 0;
            for (int tile_index = 0; tile_index < door_width; tile_index++) {
                door_tiles_length += snprintf(
                    door_tiles_string + door_tiles_length,
                    sizeof(door_tiles_string) - (size_t)door_tiles_length,
                    "%s%d,%d",
                    tile_index ? ";" : "",
                    door_rectangle->x + tile_index,
                    door_rectangle->y
                );
            }

            int letter_index_for_this_door = door_letter_index_by_position[door_iteration_index];
            char door_letter_suffix = 'a' + letter_index_for_this_door;

            char entity_name_string[64];
            snprintf(
                entity_name_string,
                sizeof(entity_name_string),
                "door_entity_%d_%d-%c",
                door_rectangle->room_a,
                door_rectangle->room_b,
                door_letter_suffix
            );

            char entity_buffer[1024];
            int entity_buffer_length = snprintf(
                entity_buffer,
                sizeof(entity_buffer),
                "  <object id=\"%d\" name=\"%s\" x=\"%d\" y=\"%d\" width=\"%d\" height=\"%d\">\n"
                "   <properties>\n"
                "    <property name=\"animationtype\" value=\"proximity-door\"/>\n"
                "    <property name=\"door_tiles\" value=\"%s\"/>\n"
                "    <property name=\"entityprefab\" value=\"../prefabs/door.ent\"/>\n"
                "    <property name=\"proximity_radius\" type=\"int\" value=\"8\"/>\n"
                "   </properties>\n"
                "  </object>\n",
                entity_object_id,
                entity_name_string,
                entity_x_position,
                entity_y_position,
                entity_width,
                entity_height,
                door_tiles_string
            );

            // Clamp to what snprintf actually wrote, so a future
            // buffer-size/content mismatch can't read past the stack buffer
            // and leak embedded NULs into the XML.
            if (entity_buffer_length < 0) entity_buffer_length = 0;
            if ((size_t)entity_buffer_length >= sizeof(entity_buffer))
                entity_buffer_length = (int)sizeof(entity_buffer) - 1;

            if (entLen + (size_t)entity_buffer_length + 1 > entCap) {
                entCap *= 2;
                char *reallocated_entities_xml = (char *)realloc(entitiesXml, entCap);
                if (!reallocated_entities_xml) {
                    free(door_letter_index_by_position);
                    free(entitiesXml);
                    return NULL;
                }
                entitiesXml = reallocated_entities_xml;
            }
            memcpy(entitiesXml + entLen, entity_buffer, (size_t)entity_buffer_length);
            entLen += (size_t)entity_buffer_length;
        }
        free(door_letter_index_by_position);
    }

    // --- Acid emitter entities ---
    for (int i = 0; i < acid_room_count; i++) {
        const RoomAreaRect *r = acid_rooms[i];
        int entity_object_id = (*next_object_id)++;
        char acid_buf[512];
        int n_acid = snprintf(
            acid_buf, sizeof(acid_buf),
            "  <object id=\"%d\" name=\"acid_emitter_room_%d\" x=\"%d\" y=\"%d\" width=\"%d\" height=\"%d\">\n"
            "   <properties>\n"
            "    <property name=\"entityprefab\" value=\"../prefabs/acid_emitter.ent\"/>\n"
            "    <property name=\"room_id\" type=\"int\" value=\"%d\"/>\n"
            "   </properties>\n"
            "  </object>\n",
            entity_object_id,
            r->room_id,
            r->x * 32, r->y * 32,
            r->w * 32, r->h * 32,
            r->room_id);
        // Clamp to the actual bytes snprintf wrote into acid_buf. If the
        // block ever grows past the buffer, snprintf reports what WOULD be
        // written (possibly > sizeof acid_buf) while the buffer is
        // truncated + NUL terminated; copying n_acid bytes would then drag
        // a '\0' into entitiesXml and truncate downstream strlen() calls.
        if (n_acid < 0) n_acid = 0;
        if ((size_t)n_acid >= sizeof(acid_buf)) n_acid = (int)sizeof(acid_buf) - 1;
        if (entLen + (size_t)n_acid + 1 > entCap) {
            entCap *= 2;
            char *tmp = (char *)realloc(entitiesXml, entCap);
            if (!tmp) { free(entitiesXml); return NULL; }
            entitiesXml = tmp;
        }
        memcpy(entitiesXml + entLen, acid_buf, (size_t)n_acid);
        entLen += (size_t)n_acid;
    }
    entitiesXml[entLen] = '\0';
    *out_len = entLen;
    return entitiesXml;
}
