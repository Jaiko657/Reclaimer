// Phase 06 / objects — emit the <object> XML rows that make up the Areas
// objectgroup: one rect per room-area tile group, one rect per door.

#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#include "internal.h"

char *export_build_areas_objects_xml(const Areas *areas, int *next_object_id, size_t *out_len) {
    *out_len = 0;
    if (!areas) {
        char *empty = (char *)malloc(1);
        if (empty) empty[0] = '\0';
        return empty;
    }

    size_t objCap = 4096;
    char *objectsXml = (char *)malloc(objCap);
    if (!objectsXml) return NULL;
    objectsXml[0] = '\0';

    size_t objLen = 0;

    // Room <object> rows. Each room exposes 5 custom properties (room_type,
    // distance_from_start, importance, door_count, room_color).
    for (int i = 0; i < areas->room_count; ++i) {
        const RoomAreaRect *r = &areas->rooms[i];
        int id = (*next_object_id)++;
        int x = r->x * 32;
        int y = r->y * 32;
        int width = r->w * 32;
        int height = r->h * 32;
        int areaId = r->room_id;

        const char *room_type = "unknown";
        int distance_from_start = -1;
        double importance = 0.0;
        int door_count = 0;
        const char *color = "Unknown";
        if (areas->room_meta && areaId >= 0 && areaId < areas->room_meta_count) {
            const RoomMeta *m = &areas->room_meta[areaId];
            room_type = area_type_name(m->area_type);
            distance_from_start = m->distance_from_start;
            importance = m->importance;
            door_count = m->door_count;
            color = room_color_name(m->color);
        }

        char importance_buf[32];
        snprintf(importance_buf, sizeof(importance_buf), "%.6f", importance);

        char buf[512];
        int n = snprintf(
            buf, sizeof(buf),
            "  <object id=\"%d\" x=\"%d\" y=\"%d\" width=\"%d\" height=\"%d\">\n"
            "   <properties>\n"
            "    <property name=\"AreaType\" value=\"room\"/>\n"
            "    <property name=\"area_id\" value=\"%d\"/>\n"
            "    <property name=\"room_type\" value=\"%s\"/>\n"
            "    <property name=\"distance_from_start\" type=\"int\" value=\"%d\"/>\n"
            "    <property name=\"importance\" type=\"float\" value=\"%s\"/>\n"
            "    <property name=\"door_count\" type=\"int\" value=\"%d\"/>\n"
            "    <property name=\"room_color\" value=\"%s\"/>\n"
            "   </properties>\n"
            "  </object>\n",
            id, x, y, width, height, areaId,
            room_type, distance_from_start, importance_buf, door_count, color);
        if (objLen + (size_t)n + 1 > objCap) {
            objCap *= 2;
            char *tmp = (char *)realloc(objectsXml, objCap);
            if (!tmp) { free(objectsXml); return NULL; }
            objectsXml = tmp;
        }
        memcpy(objectsXml + objLen, buf, (size_t)n);
        objLen += (size_t)n;
    }

    for (int i = 0; i < areas->door_count; ++i) {
        const DoorAreaRect *dr = &areas->doors[i];
        int id = (*next_object_id)++;
        int x = dr->x * 32;
        int y = dr->y * 32;
        int width = dr->w * 32;
        int height = dr->h * 32;
        int roomA = dr->room_a;
        int roomB = dr->room_b;
        char buf[256];
        int n = snprintf(
            buf, sizeof(buf),
            "  <object id=\"%d\" x=\"%d\" y=\"%d\" width=\"%d\" height=\"%d\">\n"
            "   <properties>\n"
            "    <property name=\"AreaType\" value=\"door\"/>\n"
            "    <property name=\"room_a\" value=\"%d\"/>\n"
            "    <property name=\"room_b\" value=\"%d\"/>\n"
            "   </properties>\n"
            "  </object>\n",
            id, x, y, width, height, roomA, roomB);
        if (objLen + (size_t)n + 1 > objCap) {
            objCap *= 2;
            char *tmp = (char *)realloc(objectsXml, objCap);
            if (!tmp) { free(objectsXml); return NULL; }
            objectsXml = tmp;
        }
        memcpy(objectsXml + objLen, buf, (size_t)n);
        objLen += (size_t)n;
    }
    objectsXml[objLen] = '\0';
    *out_len = objLen;
    return objectsXml;
}
