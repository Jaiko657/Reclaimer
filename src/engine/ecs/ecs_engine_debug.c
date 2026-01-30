#if DEBUG_BUILD

#include "engine/ecs/ecs_engine.h"
#include "engine/debug/debug_commands/debug_command_registry.h"
#include "engine/runtime/name_entity_map.h"
#include "engine/runtime/name_entity_map_internal.h"
#include "engine/runtime/room_entity_map.h"
#include "engine/world/world_areas.h"
#include "shared/components_meta.h"

#include <string.h>
#include <stdio.h>

static void handle_get_ecs_details(const char* args)
{
    (void)args;
    int alive = 0;
    for (int i = 0; i < ECS_MAX_ENTITIES; ++i) {
        if (ecs_alive_idx(i)) alive++;
    }
    printf("entities_alive: %d\n", alive);
    const size_t n = sizeof(k_component_meta) / sizeof(k_component_meta[0]);
    for (size_t c = 0; c < n; ++c) {
        const ComponentMask m = k_component_meta[c].mask;
        int count = 0;
        for (int i = 0; i < ECS_MAX_ENTITIES; ++i) {
            if (ecs_alive_idx(i) && (ecs_mask[i] & m)) count++;
        }
        printf("  %s: %d\n", k_component_meta[c].name, count);
    }
}

static void handle_set_entity_name(const char* args)
{
    if (!args) return;
    unsigned int idx = 0, gen = 0;
    char name_buf[128] = {0};

    // Parse: "<idx> <gen> <name...>"
    int consumed = 0;
    if (sscanf(args, "%u %u %n", &idx, &gen, &consumed) < 2 || consumed <= 0) {
        return;
    }

    const char* name = args + consumed;
    while (*name == ' ' || *name == '\t') name++;
    if (*name == '\0') return;

    ecs_entity_t e = { .idx = idx, .gen = gen };
    if (!ecs_alive_handle(e)) {
        printf("entity_name: entity %u:%u not alive\n", idx, gen);
        return;
    }

    int i = ent_index_checked(e);
    if (i < 0) return;

    // Truncate to cmp_name buffer size.
    snprintf(name_buf, sizeof(name_buf), "%s", name);
    cmp_add_name(e, name_buf);
    printf("entity_name: set %u:%u -> \"%s\"\n", idx, gen, name_buf);
}

static void handle_get_entity_name(const char* args)
{
    if (!args) return;
    unsigned int idx = 0, gen = 0;
    if (sscanf(args, "%u %u", &idx, &gen) != 2) return;

    ecs_entity_t e = { .idx = idx, .gen = gen };
    int i = ent_index_checked(e);
    if (i < 0 || !(ecs_mask[i] & CMP_NAME) || cmp_name[i].name[0] == '\0') {
        printf("entity_name: %u:%u -> <none>\n", idx, gen);
        return;
    }
    printf("entity_name: %u:%u -> \"%s\"\n", idx, gen, cmp_name[i].name);
}

static void handle_set_entity_pos(const char* args)
{
    if (!args) return;
    unsigned int idx = 0, gen = 0;
    float x = 0.0f, y = 0.0f;
    if (sscanf(args, "%u %u %f %f", &idx, &gen, &x, &y) != 4) return;

    ecs_entity_t e = { .idx = idx, .gen = gen };
    if (!ecs_alive_handle(e)) {
        printf("entity_pos: entity %u:%u not alive\n", idx, gen);
        return;
    }
    int i = ent_index_checked(e);
    if (i < 0) return;

    if (!(ecs_mask[i] & CMP_POS)) {
        cmp_add_position(e, x, y);
    } else {
        cmp_pos[i].x = x;
        cmp_pos[i].y = y;
    }
    printf("entity_pos: set %u:%u -> %.1f %.1f\n", idx, gen, x, y);
}

static void handle_get_entity_pos(const char* args)
{
    if (!args) return;
    unsigned int idx = 0, gen = 0;
    if (sscanf(args, "%u %u", &idx, &gen) != 2) return;

    ecs_entity_t e = { .idx = idx, .gen = gen };
    int i = ent_index_checked(e);
    if (i < 0 || !(ecs_mask[i] & CMP_POS)) {
        printf("entity_pos: %u:%u -> none\n", idx, gen);
        return;
    }
    printf("entity_pos: %u:%u -> %.1f %.1f\n", idx, gen, cmp_pos[i].x, cmp_pos[i].y);
}

static void handle_set_entity_vel(const char* args)
{
    if (!args) return;
    unsigned int idx = 0, gen = 0;
    float vx = 0.0f, vy = 0.0f;
    int dir = (int)DIR_SOUTH;
    if (sscanf(args, "%u %u %f %f %d", &idx, &gen, &vx, &vy, &dir) < 4) return;

    if (dir < 0 || dir > (int)DIR_NORTHWEST) dir = (int)DIR_SOUTH;

    ecs_entity_t e = (ecs_entity_t){ .idx = idx, .gen = gen };
    if (!ecs_alive_handle(e)) {
        printf("entity_vel: entity %u:%u not alive\n", idx, gen);
        return;
    }
    cmp_add_velocity(e, vx, vy, (facing_t)dir);
    printf("entity_vel: set %u:%u -> (%.2f, %.2f) dir=%d\n", idx, gen, vx, vy, dir);
}

static void handle_get_entity_vel(const char* args)
{
    if (!args) return;
    unsigned int idx = 0, gen = 0;
    if (sscanf(args, "%u %u", &idx, &gen) != 2) return;

    ecs_entity_t e = { .idx = idx, .gen = gen };
    int i = ent_index_checked(e);
    if (i < 0 || !(ecs_mask[i] & CMP_VEL)) {
        printf("entity_vel: %u:%u -> none\n", idx, gen);
        return;
    }
    printf("entity_vel: %u:%u -> (%.2f, %.2f) dir=%d\n",
           idx, gen, cmp_vel[i].x, cmp_vel[i].y, (int)cmp_vel[i].facing.rawDir);
}

static void handle_set_entity_col(const char* args)
{
    if (!args) return;
    unsigned int idx = 0, gen = 0;
    float hx = 0.0f, hy = 0.0f;
    if (sscanf(args, "%u %u %f %f", &idx, &gen, &hx, &hy) != 4) return;

    ecs_entity_t e = { .idx = idx, .gen = gen };
    if (!ecs_alive_handle(e)) {
        printf("entity_col: entity %u:%u not alive\n", idx, gen);
        return;
    }
    cmp_add_size(e, hx, hy);
    printf("entity_col: set %u:%u -> (hx=%.2f, hy=%.2f)\n", idx, gen, hx, hy);
}

static void handle_get_entity_col(const char* args)
{
    if (!args) return;
    unsigned int idx = 0, gen = 0;
    if (sscanf(args, "%u %u", &idx, &gen) != 2) return;

    ecs_entity_t e = { .idx = idx, .gen = gen };
    int i = ent_index_checked(e);
    if (i < 0 || !(ecs_mask[i] & CMP_COL)) {
        printf("entity_col: %u:%u -> none\n", idx, gen);
        return;
    }
    printf("entity_col: %u:%u -> (hx=%.2f, hy=%.2f)\n", idx, gen, cmp_col[i].hx, cmp_col[i].hy);
}

static PhysicsType parse_phys_type(const char* s, PhysicsType fallback)
{
    if (!s) return fallback;
    if (strcmp(s, "dynamic") == 0) return PHYS_DYNAMIC;
    if (strcmp(s, "kinematic") == 0) return PHYS_KINEMATIC;
    if (strcmp(s, "static") == 0) return PHYS_STATIC;
    return fallback;
}

static const char* phys_type_name(PhysicsType t)
{
    switch (t) {
        case PHYS_DYNAMIC:  return "dynamic";
        case PHYS_KINEMATIC:return "kinematic";
        case PHYS_STATIC:   return "static";
        default:            return "?";
    }
}

static void handle_set_entity_phys_body(const char* args)
{
    if (!args) return;
    unsigned int idx = 0, gen = 0;
    char type_buf[16] = {0};
    float mass = 0.0f;
    unsigned int cat = 0, mask = 0;
    int parsed = sscanf(args, "%u %u %15s %f %u %u", &idx, &gen, type_buf, &mass, &cat, &mask);
    if (parsed < 4) return; // idx gen type mass required

    PhysicsType pt = parse_phys_type(type_buf, PHYS_DYNAMIC);

    ecs_entity_t e = { .idx = idx, .gen = gen };
    if (!ecs_alive_handle(e)) {
        printf("entity_phys_body: entity %u:%u not alive\n", idx, gen);
        return;
    }
    if (parsed >= 6) {
        cmp_add_phys_body(e, pt, mass, cat, mask);
    } else {
        // Preserve existing bits if present.
        int i = ent_index_checked(e);
        unsigned int cur_cat = 0, cur_mask = 0;
        if (i >= 0 && (ecs_mask[i] & CMP_PHYS_BODY)) {
            cur_cat  = cmp_phys_body[i].category_bits;
            cur_mask = cmp_phys_body[i].mask_bits;
        }
        cmp_add_phys_body(e, pt, mass, cur_cat, cur_mask);
    }
    printf("entity_phys_body: set %u:%u -> type=%s mass=%.2f cat=0x%08X mask=0x%08X\n",
           idx, gen, phys_type_name(pt), mass,
           (parsed >= 6) ? cat : cmp_phys_body[ent_index_checked(e)].category_bits,
           (parsed >= 6) ? mask : cmp_phys_body[ent_index_checked(e)].mask_bits);
}

static void handle_get_entity_phys_body(const char* args)
{
    if (!args) return;
    unsigned int idx = 0, gen = 0;
    if (sscanf(args, "%u %u", &idx, &gen) != 2) return;

    ecs_entity_t e = { .idx = idx, .gen = gen };
    int i = ent_index_checked(e);
    if (i < 0 || !(ecs_mask[i] & CMP_PHYS_BODY)) {
        printf("entity_phys_body: %u:%u -> none\n", idx, gen);
        return;
    }
    const cmp_phys_body_t* pb = &cmp_phys_body[i];
    printf("entity_phys_body: %u:%u -> type=%s mass=%.2f cat=0x%08X mask=0x%08X\n",
           idx, gen, phys_type_name(pb->type), pb->mass, pb->category_bits, pb->mask_bits);
}

static void handle_set_entity_trigger(const char* args)
{
    if (!args) return;
    unsigned int idx = 0, gen = 0;
    float pad = 0.0f;
    if (sscanf(args, "%u %u %f", &idx, &gen, &pad) != 3) return;

    ecs_entity_t e = { .idx = idx, .gen = gen };
    int i = ent_index_checked(e);
    if (i < 0 || !(ecs_mask[i] & CMP_TRIGGER)) {
        printf("entity_trigger: %u:%u -> none (no trigger component)\n", idx, gen);
        return;
    }
    cmp_trigger[i].pad = pad;
    printf("entity_trigger: set %u:%u pad=%.2f\n", idx, gen, pad);
}

static void handle_get_entity_trigger(const char* args)
{
    if (!args) return;
    unsigned int idx = 0, gen = 0;
    if (sscanf(args, "%u %u", &idx, &gen) != 2) return;

    ecs_entity_t e = { .idx = idx, .gen = gen };
    int i = ent_index_checked(e);
    if (i < 0 || !(ecs_mask[i] & CMP_TRIGGER)) {
        printf("entity_trigger: %u:%u -> none\n", idx, gen);
        return;
    }
    const cmp_trigger_t* t = &cmp_trigger[i];
    printf("entity_trigger: %u:%u -> pad=%.2f target_mask=0x%016llX match=%d\n",
           idx, gen, t->pad, (unsigned long long)t->target_mask, (int)t->match);
}

static const char* billboard_state_short(billboard_state_t s)
{
    switch (s) {
        case BILLBOARD_INACTIVE: return "inactive";
        case BILLBOARD_ACTIVE:   return "active";
        default:                 return "?";
    }
}

static billboard_state_t parse_billboard_state(const char* s, billboard_state_t fallback)
{
    if (!s) return fallback;
    if (strcmp(s, "active") == 0) return BILLBOARD_ACTIVE;
    if (strcmp(s, "inactive") == 0) return BILLBOARD_INACTIVE;
    return fallback;
}

static void handle_set_entity_billboard(const char* args)
{
    if (!args) return;
    unsigned int idx = 0, gen = 0;
    float y_off = 0.0f, linger = 0.0f;
    char state_buf[16] = {0};

    int consumed = 0;
    if (sscanf(args, "%u %u %f %f %15s %n", &idx, &gen, &y_off, &linger, state_buf, &consumed) < 4) return;

    const char* text = args + consumed;
    while (*text == ' ' || *text == '\t') text++;

    ecs_entity_t e = { .idx = idx, .gen = gen };
    int i = ent_index_checked(e);
    if (i < 0 || !(ecs_mask[i] & CMP_BILLBOARD)) {
        printf("entity_billboard: %u:%u -> none (no billboard component)\n", idx, gen);
        return;
    }

    if (*text != '\0') {
        strncpy(cmp_billboard[i].text, text, sizeof(cmp_billboard[i].text) - 1);
        cmp_billboard[i].text[sizeof(cmp_billboard[i].text) - 1] = '\0';
    }
    cmp_billboard[i].y_offset = y_off;
    cmp_billboard[i].linger   = linger;
    cmp_billboard[i].state    = parse_billboard_state(state_buf, cmp_billboard[i].state);
    printf("entity_billboard: set %u:%u -> text=\"%.24s\" y_off=%.1f linger=%.1f state=%s\n",
           idx, gen, cmp_billboard[i].text, y_off, linger, billboard_state_short(cmp_billboard[i].state));
}

static void handle_get_entity_billboard(const char* args)
{
    if (!args) return;
    unsigned int idx = 0, gen = 0;
    if (sscanf(args, "%u %u", &idx, &gen) != 2) return;

    ecs_entity_t e = { .idx = idx, .gen = gen };
    int i = ent_index_checked(e);
    if (i < 0 || !(ecs_mask[i] & CMP_BILLBOARD)) {
        printf("entity_billboard: %u:%u -> none\n", idx, gen);
        return;
    }
    const cmp_billboard_t* b = &cmp_billboard[i];
    printf("entity_billboard: %u:%u -> text=\"%.24s\" y_off=%.1f linger=%.1f state=%s\n",
           idx, gen, b->text, b->y_offset, b->linger, billboard_state_short(b->state));
}

static void handle_get_room_entity_map(const char* args)
{
    (void)args;
    const world_areas_t* areas = world_areas_get();
    if (!areas) {
        printf("room_entity_map: world_areas not loaded\n");
        return;
    }

    for (int ri = 0; ri < areas->room_count; ++ri) {
        int room_id = areas->rooms[ri].id;
        const room_entity_list_t* list = room_entity_map_get(room_id);
        if (!list) continue;

        printf("room %d: ", room_id);
        if (list->count == 0) {
            printf("(empty)\n");
        } else {
            for (int i = 0; i < list->count; ++i) {
                int e = list->entity_idx[i];
                if (i > 0) printf(", ");
                printf("%d", e);
            }
            printf("\n");
        }
    }
}

static void handle_get_name_entity_map(const char* args)
{
    (void)args;
    name_entity_map_debug_print_all();
}

void debug_command_register_ecs(void)
{
    dbgcmd_register_get("ecs_details", handle_get_ecs_details);
    dbgcmd_register_get("room_entity_map", handle_get_room_entity_map);
    dbgcmd_register_get("name_entity_map", handle_get_name_entity_map);
    dbgcmd_register_set("entity_name", handle_set_entity_name);
    dbgcmd_register_get("entity_name", handle_get_entity_name);
    dbgcmd_register_set("entity_pos", handle_set_entity_pos);
    dbgcmd_register_get("entity_pos", handle_get_entity_pos);
    dbgcmd_register_set("entity_vel", handle_set_entity_vel);
    dbgcmd_register_get("entity_vel", handle_get_entity_vel);
    dbgcmd_register_set("entity_col", handle_set_entity_col);
    dbgcmd_register_get("entity_col", handle_get_entity_col);
    dbgcmd_register_set("entity_phys_body", handle_set_entity_phys_body);
    dbgcmd_register_get("entity_phys_body", handle_get_entity_phys_body);
    dbgcmd_register_set("entity_trigger", handle_set_entity_trigger);
    dbgcmd_register_get("entity_trigger", handle_get_entity_trigger);
    dbgcmd_register_set("entity_billboard", handle_set_entity_billboard);
    dbgcmd_register_get("entity_billboard", handle_get_entity_billboard);
}

#endif

