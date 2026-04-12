// Phase 06 / tmx — top-level orchestrator. Collects CSV layers, the optional
// decoration_door_trim layer, mech trim / containers layers (from placement),
// the Areas objectgroup, and the entities objectgroup (doors + acid emitters
// + placement entities) then stitches them into the final TMX document.
//
// before writing the header — the layout of the id space depends on which
// optional layers are present.

#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#include "internal.h"
#include "../../entities.h"
#include "../../phases/08_decorations/decorations.h"

// Serialise an int[] tile layer as row-major CSV (same formatting as the
// background/walls CSVs). Caller frees.
static char *csv_from_int_layer(const int *layer, int len) {
    if (!layer || len <= 0) return NULL;
    size_t cap = (size_t)len * 8 + 8;
    char *buf = (char *)malloc(cap);
    if (!buf) return NULL;
    size_t off = 0;
    buf[0] = '\0';
    for (int i = 0; i < len; ++i) {
        char tmp[32];
        int n = snprintf(tmp, sizeof(tmp), "%d", layer[i]);
        if (off + (size_t)n + 2 > cap) break;
        memcpy(buf + off, tmp, (size_t)n);
        off += (size_t)n;
        if (i != len - 1) buf[off++] = ',';
    }
    buf[off] = '\0';
    return buf;
}

//   integers render as "16", fractionals as (toFixed(3) with trailing zeros
//   dropped). We pass through integers directly and format fractions with
//   toFixed(3) result.
static void fmt_coord(double v, char *out, size_t cap) {
    double rounded = v < 0 ? -v : v;
    long long iv = (long long)v;
    if ((double)iv == v) {
        snprintf(out, cap, "%lld", iv);
        return;
    }
    (void)rounded;
    // 3-decimal fixed + strip trailing zeros + strip trailing '.'
    char tmp[32];
    snprintf(tmp, sizeof(tmp), "%.3f", v);
    size_t len = strlen(tmp);
    while (len > 0 && tmp[len - 1] == '0') tmp[--len] = '\0';
    if (len > 0 && tmp[len - 1] == '.') tmp[--len] = '\0';
    snprintf(out, cap, "%s", tmp);
}

// Emit a single placement entity as an <object> row. Matches renderObjectXml
static int render_placement_entity(char *buf, size_t cap, int id, const PlacedEntity *e) {
    char x_str[32], y_str[32];
    fmt_coord(e->x, x_str, sizeof(x_str));
    fmt_coord(e->y, y_str, sizeof(y_str));

    // entityprefab: ent.prefab }, ent.properties || {}) which places it first).
    size_t used = (size_t)snprintf(buf, cap,
        "  <object id=\"%d\" name=\"%s\" x=\"%s\" y=\"%s\" width=\"%d\" height=\"%d\">\n"
        "   <properties>\n"
        "    <property name=\"entityprefab\" value=\"%s\"/>\n",
        id, e->name, x_str, y_str, e->w, e->h, e->prefab);
    if (used >= cap) return (int)used;

    for (int i = 0; i < e->prop_count; ++i) {
        const EntityProp *p = &e->props[i];
        char line[192];
        int n = 0;
        switch (p->type) {
            case ENTITY_PROP_STRING:
                n = snprintf(line, sizeof(line), "    <property name=\"%s\" value=\"%s\"/>\n", p->name, p->str);
                break;
            case ENTITY_PROP_INT:
                n = snprintf(line, sizeof(line), "    <property name=\"%s\" type=\"int\" value=\"%d\"/>\n", p->name, p->ival);
                break;
            case ENTITY_PROP_FLOAT: {
                char vbuf[32];
                fmt_coord(p->fval, vbuf, sizeof(vbuf));
                n = snprintf(line, sizeof(line), "    <property name=\"%s\" type=\"float\" value=\"%s\"/>\n", p->name, vbuf);
                break;
            }
            case ENTITY_PROP_NONE:
            default:
                continue;
        }
        if (n < 0 || used + (size_t)n >= cap) return (int)(used + (size_t)n);
        memcpy(buf + used, line, (size_t)n);
        used += (size_t)n;
    }

    int n = snprintf(buf + used, cap - used, "   </properties>\n  </object>\n");
    if (n < 0) return -1;
    used += (size_t)n;
    return (int)used;
}

// Append text to a growable buffer. Returns 0 on OOM.
static int buf_append(char **pbuf, size_t *plen, size_t *pcap, const char *src, size_t n) {
    if (*plen + n + 1 > *pcap) {
        size_t new_cap = *pcap ? *pcap : 4096;
        while (new_cap < *plen + n + 1) new_cap *= 2;
        char *nb = (char *)realloc(*pbuf, new_cap);
        if (!nb) return 0;
        *pbuf = nb;
        *pcap = new_cap;
    }
    memcpy(*pbuf + *plen, src, n);
    *plen += n;
    (*pbuf)[*plen] = '\0';
    return 1;
}

// Render one decoration object group ("<objectgroup name=X>...") body. On
// return, `*next_object_id` has been advanced past all emitted object ids.
// Returns a newly-allocated string (caller frees) or NULL if the layer is
// empty. The returned body already includes leading/trailing `\n` so it
static char *build_deco_object_group(const DecoObjectList *objs, int layer_id,
                                      const char *layer_name, int *next_object_id) {
    if (!objs || objs->count == 0) return NULL;
    // Upper-bound: ~128 bytes per object. Grow with realloc.
    size_t cap = 256 + (size_t)objs->count * 128;
    char *buf = malloc(cap);
    if (!buf) return NULL;
    size_t off = 0;

    int n = snprintf(buf + off, cap - off,
        " <objectgroup id=\"%d\" name=\"%s\">\n", layer_id, layer_name);
    off += (size_t)n;

    for (int i = 0; i < objs->count; i++) {
        const DecoObject *o = &objs->data[i];
        int id = (*next_object_id)++;
        char x_str[32], y_str[32];
        fmt_coord((double)o->x, x_str, sizeof(x_str));
        fmt_coord((double)o->y, y_str, sizeof(y_str));
        char line[256];
        int m = snprintf(line, sizeof(line),
            "  <object id=\"%d\" gid=\"%u\" x=\"%s\" y=\"%s\" width=\"32\" height=\"32\"/>\n",
            id, o->gid, x_str, y_str);
        if (off + (size_t)m + 64 > cap) {
            cap = (off + (size_t)m + 1024) * 2;
            char *nb = realloc(buf, cap);
            if (!nb) { free(buf); return NULL; }
            buf = nb;
        }
        memcpy(buf + off, line, (size_t)m);
        off += (size_t)m;
    }
    n = snprintf(buf + off, cap - off, " </objectgroup>\n");
    off += (size_t)n;
    buf[off] = '\0';
    return buf;
}

// CSV for the screens tile layer — renders a uint32_t[] as row-major ints.
static char *csv_from_screens_layer(const int32_t *layer, int len) {
    if (!layer || len <= 0) return NULL;
    size_t cap = (size_t)len * 8 + 8;
    char *buf = malloc(cap);
    if (!buf) return NULL;
    size_t off = 0;
    for (int i = 0; i < len; i++) {
        char tmp[32];
        int m = snprintf(tmp, sizeof(tmp), "%d", (int)layer[i]);
        if (off + (size_t)m + 2 > cap) break;
        memcpy(buf + off, tmp, (size_t)m);
        off += (size_t)m;
        if (i != len - 1) buf[off++] = ',';
    }
    buf[off] = '\0';
    return buf;
}

static bool screens_has_any(const int32_t *layer, int len) {
    if (!layer || len <= 0) return false;
    for (int i = 0; i < len; i++) if (layer[i] != 0) return true;
    return false;
}

char *dungeon_to_tmx(const Dungeon *d, const Areas *areas, const char *log_comment,
                    const DungeonConfig *cfg, const Placement *placement,
                    const Decorations *decorations) {
    if (!d || !d->grid.cells || !d->tiled_background || !d->tiled_walls) return NULL;
    const Grid2D *g = &d->grid;
    int w = g->width;
    int h = g->height;
    int cells = w * h;

    char *bgCsv = NULL, *wallCsv = NULL;
    size_t bgLen = 0, wallLen = 0;
    if (export_build_csv_layers(d, &bgCsv, &bgLen, &wallCsv, &wallLen) != 0) return NULL;

    int hasAreas = areas && (areas->room_count > 0 || areas->door_count > 0);
    int add_door_entities = cfg && cfg->add_doors;
    int add_door_trim = cfg && cfg->add_door_trim;
    int hasDoorTrim = add_door_trim && hasAreas && areas->door_count > 0 && areas->room_meta;

    // --- Acid emitter rooms (needed now to know if the entities layer is non-empty) ---
    const RoomAreaRect **acid_rooms = NULL;
    int acid_room_count = 0;
    if (cfg && cfg->add_acid_danger_rooms) {
        acid_rooms = export_collect_acid_rooms(areas, &acid_room_count);
    }

    int hasMechTrim = placement && placement->mech_trim != NULL;
    int hasMechContainers = placement && placement->mech_containers != NULL;
    int placementEntityCount = placement ? placement->entity_count : 0;

    // Decoration layers (phase 08). Any non-empty list / non-zero screens layer
    // triggers an emitted layer + id allocation.
    int hasDecoComputers = decorations && decorations->computers.count > 0;
    int hasDecoTeaching  = decorations && decorations->teaching.count  > 0;
    int hasDecoBoxes     = decorations && decorations->boxes.count     > 0;
    int hasDecoBins      = decorations && decorations->bins.count      > 0;
    int hasDecoScreens   = decorations && screens_has_any(decorations->screens, w * h);

    //                                    || acid_rooms.length > 0
    //                                    || placementEntities.length > 0.
    int hasDoorAreas = hasAreas && areas->door_count > 0;
    int hasEntities = (hasDoorAreas && add_door_entities) ||
                      acid_room_count > 0 ||
                      placementEntityCount > 0;

    int nextLayerId = 3;
    int decorationTrimLayerId = 0;
    if (hasDoorTrim) decorationTrimLayerId = nextLayerId++;
    int mechTrimLayerId = 0;
    if (hasMechTrim) mechTrimLayerId = nextLayerId++;
    int mechContainersLayerId = 0;
    if (hasMechContainers) mechContainersLayerId = nextLayerId++;
    // Decoration ids allocate in this order:
    // computers, teaching, boxes, screens, bins. Note XML emission order
    // differs — see the layer-write block below.
    int decoComputersLayerId = 0;
    if (hasDecoComputers) decoComputersLayerId = nextLayerId++;
    int decoTeachingLayerId = 0;
    if (hasDecoTeaching)  decoTeachingLayerId  = nextLayerId++;
    int decoBoxesLayerId = 0;
    if (hasDecoBoxes)     decoBoxesLayerId     = nextLayerId++;
    int decoScreensLayerId = 0;
    if (hasDecoScreens)   decoScreensLayerId   = nextLayerId++;
    int decoBinsLayerId = 0;
    if (hasDecoBins)      decoBinsLayerId      = nextLayerId++;
    int areasLayerId = 0;
    if (hasAreas) areasLayerId = nextLayerId++;
    int entitiesLayerId = 0;
    if (hasEntities) entitiesLayerId = nextLayerId++;

    int nextObjectId = 1;

    // --- Build optional CSV/XML fragments ---
    char *trimCsv = NULL;
    if (hasDoorTrim) trimCsv = export_build_door_trim_csv(d, areas);

    char *mechTrimCsv = NULL;
    char *mechContainersCsv = NULL;
    if (hasMechTrim) mechTrimCsv = csv_from_int_layer(placement->mech_trim, cells);
    if (hasMechContainers) mechContainersCsv = csv_from_int_layer(placement->mech_containers, cells);

    size_t objLen = 0;
    char *objectsXml = NULL;
    if (hasAreas) {
        objectsXml = export_build_areas_objects_xml(areas, &nextObjectId, &objLen);
        if (!objectsXml) {
            free(acid_rooms); free(bgCsv); free(wallCsv); free(trimCsv);
            free(mechTrimCsv); free(mechContainersCsv);
            return NULL;
        }
    } else {
        objectsXml = (char *)malloc(1);
        if (!objectsXml) {
            free(acid_rooms); free(bgCsv); free(wallCsv); free(trimCsv);
            free(mechTrimCsv); free(mechContainersCsv);
            return NULL;
        }
        objectsXml[0] = '\0';
    }

    // --- Build the entities objectgroup body (doors + acid + placement) ---
    // just "\n" when empty. We append per-object blocks (each already ending
    // in "\n") to match the same byte sequence.
    char *entitiesXml = NULL;
    size_t entLen = 0, entCap = 0;
    if (hasEntities) {
        if (hasDoorAreas && add_door_entities) {
            size_t dx_len = 0;
            char *dx = export_build_entities_xml(areas, cfg,
                                                 (const RoomAreaRect **)acid_rooms, acid_room_count,
                                                 &nextObjectId, &dx_len);
            if (dx) {
                entitiesXml = dx;
                // Trust the explicit out_len returned by the builder. Using
                // strlen() would truncate at any embedded '\0' byte — if one
                // slips in (e.g. from a wide snprintf) we'd silently drop the
                // tail, dropping later entity blocks invisibly.
                entLen = dx_len;
                entCap = entLen + 1;
            }
        }
        if (!entitiesXml) {
            entCap = 1024;
            entitiesXml = (char *)malloc(entCap);
            if (!entitiesXml) {
                free(acid_rooms); free(bgCsv); free(wallCsv); free(trimCsv);
                free(mechTrimCsv); free(mechContainersCsv); free(objectsXml);
                return NULL;
            }
            entitiesXml[0] = '\0';
            entLen = 0;

            // addDoors is off. When addDoors IS off but placement exists we
            // need to emit acid entries manually here.
            if (acid_room_count > 0) {
                for (int i = 0; i < acid_room_count; ++i) {
                    const RoomAreaRect *room = acid_rooms[i];
                    int id = nextObjectId++;
                    int x = room->x * 32;
                    int y = room->y * 32;
                    int width = (room->w > 0 ? room->w : 1) * 32;
                    int height = (room->h > 0 ? room->h : 1) * 32;
                    char block[512];
                    int n = snprintf(block, sizeof(block),
                        "  <object id=\"%d\" name=\"acid_emitter_room_%d\" x=\"%d\" y=\"%d\" width=\"%d\" height=\"%d\">\n"
                        "   <properties>\n"
                        "    <property name=\"entityprefab\" value=\"../prefabs/acid_emitter.ent\"/>\n"
                        "    <property name=\"room_id\" type=\"int\" value=\"%d\"/>\n"
                        "   </properties>\n"
                        "  </object>\n",
                        id, room->room_id, x, y, width, height, room->room_id);
                    if (!buf_append(&entitiesXml, &entLen, &entCap, block, (size_t)n)) break;
                }
            }
        }

        // Make sure the existing entities blob ends with '\n' so the first
        // placement entity starts on its own line (
        // objects.join("\n") byte layout).
        if (placementEntityCount > 0 && entitiesXml) {
            if (entLen == 0 || entitiesXml[entLen - 1] != '\n') {
                buf_append(&entitiesXml, &entLen, &entCap, "\n", 1);
            }
        }
        if (placementEntityCount > 0) {
            for (int i = 0; i < placementEntityCount; ++i) {
                const PlacedEntity *e = &placement->entities[i];
                int id = nextObjectId++;
                char block[1024];
                int n = render_placement_entity(block, sizeof(block), id, e);
                if (n < 0 || (size_t)n >= sizeof(block)) continue;
                if (!buf_append(&entitiesXml, &entLen, &entCap, block, (size_t)n)) break;
            }
        }
    }

    free(acid_rooms);
    acid_rooms = NULL;

    // --- Decoration fragments (after entities so object ids are contiguous) ---
    // Order . Screens is a
    // tile layer (no object ids). Each helper bumps nextObjectId.
    char *decoComputersXml = hasDecoComputers
        ? build_deco_object_group(&decorations->computers, decoComputersLayerId,
                                  "room_decoration_computers", &nextObjectId) : NULL;
    char *decoTeachingXml = hasDecoTeaching
        ? build_deco_object_group(&decorations->teaching, decoTeachingLayerId,
                                  "room_decoration_teaching", &nextObjectId) : NULL;
    char *decoBoxesXml = hasDecoBoxes
        ? build_deco_object_group(&decorations->boxes, decoBoxesLayerId,
                                  "room_decoration_boxes", &nextObjectId) : NULL;
    char *decoBinsXml = hasDecoBins
        ? build_deco_object_group(&decorations->bins, decoBinsLayerId,
                                  "room_decoration_bins", &nextObjectId) : NULL;
    char *decoScreensCsv = hasDecoScreens
        ? csv_from_screens_layer(decorations->screens, w * h) : NULL;

    // --- Stitch it all together into the final TMX document ---
    // entLen has now grown to include placement entities (if any). Add a
    // generous headroom so every <layer>/<objectgroup> wrapper fits comfortably.
    size_t entitiesXmlLen = entitiesXml ? strlen(entitiesXml) : 0;
    size_t xmlCap = 32768
                  + strlen(bgCsv) * 2 + strlen(wallCsv) * 2
                  + objLen + entitiesXmlLen
                  + (trimCsv ? strlen(trimCsv) * 2 + 512 : 0)
                  + (mechTrimCsv ? strlen(mechTrimCsv) * 2 + 512 : 0)
                  + (mechContainersCsv ? strlen(mechContainersCsv) * 2 + 512 : 0)
                  + (decoComputersXml ? strlen(decoComputersXml) + 256 : 0)
                  + (decoTeachingXml  ? strlen(decoTeachingXml)  + 256 : 0)
                  + (decoBoxesXml     ? strlen(decoBoxesXml)     + 256 : 0)
                  + (decoBinsXml      ? strlen(decoBinsXml)      + 256 : 0)
                  + (decoScreensCsv   ? strlen(decoScreensCsv)   + 512 : 0)
                  + (log_comment ? strlen(log_comment) + 64 : 0);
    char *xml = (char *)malloc(xmlCap);
    if (!xml) {
        free(bgCsv); free(wallCsv); free(trimCsv); free(objectsXml); free(entitiesXml);
        free(mechTrimCsv); free(mechContainersCsv);
        free(decoComputersXml); free(decoTeachingXml); free(decoBoxesXml);
        free(decoBinsXml); free(decoScreensCsv);
        return NULL;
    }

    int n = snprintf(
        xml, xmlCap,
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
        "<map version=\"1.10\" tiledversion=\"1.11.2\" orientation=\"orthogonal\" "
        "renderorder=\"right-down\" width=\"%d\" height=\"%d\" tilewidth=\"32\" tileheight=\"32\" "
        "nextlayerid=\"%d\" nextobjectid=\"%d\">\n",
        g->width, g->height, nextLayerId, nextObjectId);
    size_t offset = (size_t)n;

    if (log_comment && *log_comment) {
        n = snprintf(xml + offset, xmlCap - offset, "<!--\n%s\n-->\n", log_comment);
        offset += (size_t)n;
    }

    n = snprintf(
        xml + offset, xmlCap - offset,
        " <tileset firstgid=\"1\" source=\"" TILESET_TEXTURES_SOURCE "\"/>\n"
        " <tileset firstgid=\"852\" source=\"" TILESET_PROPS_SOURCE "\"/>\n"
        " <layer id=\"1\" name=\"background\" width=\"%d\" height=\"%d\">\n"
        "  <data encoding=\"csv\">%s</data>\n"
        " </layer>\n"
        "<layer id=\"2\" name=\"walls\" width=\"%d\" height=\"%d\">\n"
        "  <properties>\n"
        "   <property name=\"collision\" value=\"true\"/>\n"
        "  </properties>\n"
        "  <data encoding=\"csv\">%s</data>\n"
        " </layer>\n",
        w, g->height, bgCsv, w, g->height, wallCsv);
    offset += (size_t)n;

    if (hasDoorTrim && trimCsv) {
        n = snprintf(
            xml + offset, xmlCap - offset,
            " <layer id=\"%d\" name=\"decoration_door_trim\" width=\"%d\" height=\"%d\">\n"
            "  <data encoding=\"csv\">%s</data>\n"
            " </layer>\n",
            decorationTrimLayerId, w, g->height, trimCsv);
        offset += (size_t)n;
    }

    if (hasMechTrim && mechTrimCsv) {
        n = snprintf(
            xml + offset, xmlCap - offset,
            " <layer id=\"%d\" name=\"decoration_mech_trim\" width=\"%d\" height=\"%d\">\n"
            "  <data encoding=\"csv\">%s</data>\n"
            " </layer>\n",
            mechTrimLayerId, w, g->height, mechTrimCsv);
        offset += (size_t)n;
    }

    if (hasMechContainers && mechContainersCsv) {
        n = snprintf(
            xml + offset, xmlCap - offset,
            " <layer id=\"%d\" name=\"decoration_mech_containers\" width=\"%d\" height=\"%d\">\n"
            "  <data encoding=\"csv\">%s</data>\n"
            " </layer>\n",
            mechContainersLayerId, w, g->height, mechContainersCsv);
        offset += (size_t)n;
    }

    // Decoration layers (screens → computers → teaching → boxes → bins).
    // XML emission order differs from id allocation order — see the
    // allocation block above.
    if (hasDecoScreens && decoScreensCsv) {
        n = snprintf(
            xml + offset, xmlCap - offset,
            " <layer id=\"%d\" name=\"room_decoration_screens\" width=\"%d\" height=\"%d\">\n"
            "  <data encoding=\"csv\">%s</data>\n"
            " </layer>\n",
            decoScreensLayerId, w, g->height, decoScreensCsv);
        offset += (size_t)n;
    }
    if (decoComputersXml) {
        size_t len = strlen(decoComputersXml);
        memcpy(xml + offset, decoComputersXml, len); offset += len;
    }
    if (decoTeachingXml) {
        size_t len = strlen(decoTeachingXml);
        memcpy(xml + offset, decoTeachingXml, len); offset += len;
    }
    if (decoBoxesXml) {
        size_t len = strlen(decoBoxesXml);
        memcpy(xml + offset, decoBoxesXml, len); offset += len;
    }
    if (decoBinsXml) {
        size_t len = strlen(decoBinsXml);
        memcpy(xml + offset, decoBinsXml, len); offset += len;
    }

    if (hasAreas) {
        n = snprintf(
            xml + offset, xmlCap - offset,
            " <objectgroup id=\"%d\" name=\"Areas\">\n%s </objectgroup>\n",
            areasLayerId, objectsXml);
        offset += (size_t)n;
    }

    if (hasEntities) {
        n = snprintf(
            xml + offset, xmlCap - offset,
            " <objectgroup id=\"%d\" name=\"entities\">\n%s </objectgroup>\n",
            entitiesLayerId, entitiesXml ? entitiesXml : "");
        offset += (size_t)n;
    }

    n = snprintf(xml + offset, xmlCap - offset, "</map>\n");
    (void)n;

    free(bgCsv);
    free(wallCsv);
    free(trimCsv);
    free(mechTrimCsv);
    free(mechContainersCsv);
    free(decoComputersXml);
    free(decoTeachingXml);
    free(decoBoxesXml);
    free(decoBinsXml);
    free(decoScreensCsv);
    free(objectsXml);
    free(entitiesXml);
    return xml;
}
