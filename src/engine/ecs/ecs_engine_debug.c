#if DEBUG_BUILD

#include "engine/ecs/ecs_engine.h"
#include "engine/debug/debug_commands/debug_command_registry.h"
#include "engine/services/name_entity_map/name_entity_map.h"
#include "engine/services/name_entity_map/name_entity_map_internal.h"
#include "engine/services/room_entity_map/room_entity_map.h"
#include "engine/world/world_areas.h"

#include <string.h>
#include <stdio.h>

static void handle_get_ecs_details(const char* args)
{
    (void)args;
    int alive = 0;
    for (int i = 0; i < ECS_MAX_ENTITIES; ++i) {
        if (ecs_alive_idx(i)) alive++;
    }
    dbgcmd_replyf("entities_alive: %d\n", alive);
    const int component_count = ecs_component_count();
    for (int c = 0; c < component_count; ++c) {
        const ComponentMask m = ecs_component_mask((ecs_component_t)c);
        int count = 0;
        for (int i = 0; i < ECS_MAX_ENTITIES; ++i) {
            if (ecs_alive_idx(i) && (ecs_mask[i] & m)) count++;
        }
        dbgcmd_replyf("  %s: %d\n", ecs_component_name((ecs_component_t)c), count);
    }
}

static void handle_set_entity_name(const char* args)
{
    if (!args) return;
    char name_buf[128] = {0};

    ecs_entity_t e = ecs_null();
    if (!get_handle(&args, &e)) return;

    const char* name = args;
    if (*name == '\0') return;

    int i = ent_index_checked(e);
    if (i < 0) return;

    // Truncate to cmp_name buffer size.
    snprintf(name_buf, sizeof(name_buf), "%s", name);
    cmp_add_name(e, name_buf);
    dbgcmd_replyf("entity_name: set %u:%u -> \"%s\"\n", e.idx, e.gen, name_buf);
}

static void handle_get_entity_name(const char* args)
{
    if (!args) return;
    ecs_entity_t e = ecs_null();
    if (!get_handle(&args, &e)) return;
    int i = ent_index_checked(e);
    if (i < 0 || !(ecs_mask[i] & CMP_MASK(CMP_NAME)) || cmp_name[i].name[0] == '\0') {
        dbgcmd_replyf("entity_name: %u:%u -> <none>\n", e.idx, e.gen);
        return;
    }
    dbgcmd_replyf("entity_name: %u:%u -> \"%s\"\n", e.idx, e.gen, cmp_name[i].name);
}

static void handle_set_entity_pos(const char* args)
{
    if (!args) return;
    float x = 0.0f, y = 0.0f;
    ecs_entity_t e = ecs_null();
    if (!get_handle(&args, &e)) return;
    if (sscanf(args, "%f %f", &x, &y) != 2) return;

    int i = ent_index_checked(e);
    if (i < 0) return;

    if (!(ecs_mask[i] & CMP_MASK(CMP_POS))) {
        cmp_add_position(e, x, y);
    } else {
        cmp_pos[i].x = x;
        cmp_pos[i].y = y;
    }
    dbgcmd_replyf("entity_pos: set %u:%u -> %.1f %.1f\n", e.idx, e.gen, x, y);
}

static void handle_get_entity_pos(const char* args)
{
    if (!args) return;
    ecs_entity_t e = ecs_null();
    if (!get_handle(&args, &e)) return;
    int i = ent_index_checked(e);
    if (i < 0 || !(ecs_mask[i] & CMP_MASK(CMP_POS))) {
        dbgcmd_replyf("entity_pos: %u:%u -> none\n", e.idx, e.gen);
        return;
    }
    dbgcmd_replyf("entity_pos: %u:%u -> %.1f %.1f\n", e.idx, e.gen, cmp_pos[i].x, cmp_pos[i].y);
}

static void handle_set_entity_vel(const char* args)
{
    if (!args) return;
    float vx = 0.0f, vy = 0.0f;
    int dir = (int)DIR_SOUTH;
    ecs_entity_t e = ecs_null();
    if (!get_handle(&args, &e)) return;
    if (sscanf(args, "%f %f %d", &vx, &vy, &dir) < 2) return;

    if (dir < 0 || dir > (int)DIR_NORTHWEST) dir = (int)DIR_SOUTH;

    cmp_add_velocity(e, vx, vy, (facing_t)dir);
    dbgcmd_replyf("entity_vel: set %u:%u -> (%.2f, %.2f) dir=%d\n", e.idx, e.gen, vx, vy, dir);
}

static void handle_get_entity_vel(const char* args)
{
    if (!args) return;
    ecs_entity_t e = ecs_null();
    if (!get_handle(&args, &e)) return;
    int i = ent_index_checked(e);
    if (i < 0 || !(ecs_mask[i] & CMP_MASK(CMP_VEL))) {
        dbgcmd_replyf("entity_vel: %u:%u -> none\n", e.idx, e.gen);
        return;
    }
    dbgcmd_replyf("entity_vel: %u:%u -> (%.2f, %.2f) dir=%d\n",
           e.idx, e.gen, cmp_vel[i].x, cmp_vel[i].y, (int)cmp_vel[i].facing.rawDir);
}

static void handle_set_entity_col(const char* args)
{
    if (!args) return;
    float hx = 0.0f, hy = 0.0f;
    ecs_entity_t e = ecs_null();
    if (!get_handle(&args, &e)) return;
    if (sscanf(args, "%f %f", &hx, &hy) != 2) return;

    cmp_add_size(e, hx, hy);
    dbgcmd_replyf("entity_col: set %u:%u -> (hx=%.2f, hy=%.2f)\n", e.idx, e.gen, hx, hy);
}

static void handle_get_entity_col(const char* args)
{
    if (!args) return;
    ecs_entity_t e = ecs_null();
    if (!get_handle(&args, &e)) return;
    int i = ent_index_checked(e);
    if (i < 0 || !(ecs_mask[i] & CMP_MASK(CMP_COL))) {
        dbgcmd_replyf("entity_col: %u:%u -> none\n", e.idx, e.gen);
        return;
    }
    dbgcmd_replyf("entity_col: %u:%u -> (hx=%.2f, hy=%.2f)\n", e.idx, e.gen, cmp_col[i].hx, cmp_col[i].hy);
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
    ecs_entity_t e = ecs_null();
    if (!get_handle(&args, &e)) return;
    char type_buf[16] = {0};
    float mass = 0.0f;
    unsigned int cat = 0, mask = 0;
    int parsed = sscanf(args, "%15s %f %u %u", type_buf, &mass, &cat, &mask);
    if (parsed < 2) return; // type mass required

    PhysicsType pt = parse_phys_type(type_buf, PHYS_DYNAMIC);
    if (parsed >= 4) {
        cmp_add_phys_body(e, pt, mass, cat, mask);
    } else {
        // Preserve existing bits if present.
        int i = ent_index_checked(e);
        unsigned int cur_cat = 0, cur_mask = 0;
        if (i >= 0 && (ecs_mask[i] & CMP_MASK(CMP_PHYS_BODY))) {
            cur_cat  = cmp_phys_body[i].category_bits;
            cur_mask = cmp_phys_body[i].mask_bits;
        }
        cmp_add_phys_body(e, pt, mass, cur_cat, cur_mask);
    }
    dbgcmd_replyf("entity_phys_body: set %u:%u -> type=%s mass=%.2f cat=0x%08X mask=0x%08X\n",
           e.idx, e.gen, phys_type_name(pt), mass,
           (parsed >= 4) ? cat : cmp_phys_body[ent_index_checked(e)].category_bits,
           (parsed >= 4) ? mask : cmp_phys_body[ent_index_checked(e)].mask_bits);
}

static void handle_get_entity_phys_body(const char* args)
{
    if (!args) return;
    ecs_entity_t e = ecs_null();
    if (!get_handle(&args, &e)) return;
    int i = ent_index_checked(e);
    if (i < 0 || !(ecs_mask[i] & CMP_MASK(CMP_PHYS_BODY))) {
        dbgcmd_replyf("entity_phys_body: %u:%u -> none\n", e.idx, e.gen);
        return;
    }
    const cmp_phys_body_t* pb = &cmp_phys_body[i];
    dbgcmd_replyf("entity_phys_body: %u:%u -> type=%s mass=%.2f cat=0x%08X mask=0x%08X\n",
           e.idx, e.gen, phys_type_name(pb->type), pb->mass, pb->category_bits, pb->mask_bits);
}

static void handle_set_entity_trigger(const char* args)
{
    if (!args) return;
    ecs_entity_t e = ecs_null();
    if (!get_handle(&args, &e)) return;
    float pad = 0.0f;
    if (sscanf(args, "%f", &pad) != 1) return;

    int i = ent_index_checked(e);
    if (i < 0 || !(ecs_mask[i] & CMP_MASK(CMP_TRIGGER))) {
        dbgcmd_replyf("entity_trigger: %u:%u -> none (no trigger component)\n", e.idx, e.gen);
        return;
    }
    cmp_trigger[i].pad = pad;
    dbgcmd_replyf("entity_trigger: set %u:%u pad=%.2f\n", e.idx, e.gen, pad);
}

static void handle_get_entity_trigger(const char* args)
{
    if (!args) return;
    ecs_entity_t e = ecs_null();
    if (!get_handle(&args, &e)) return;
    int i = ent_index_checked(e);
    if (i < 0 || !(ecs_mask[i] & CMP_MASK(CMP_TRIGGER))) {
        dbgcmd_replyf("entity_trigger: %u:%u -> none\n", e.idx, e.gen);
        return;
    }
    const cmp_trigger_t* t = &cmp_trigger[i];
    dbgcmd_replyf("entity_trigger: %u:%u -> pad=%.2f target_mask=0x%016llX match=%d\n",
           e.idx, e.gen, t->pad, (unsigned long long)t->target_mask, (int)t->match);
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
    ecs_entity_t e = ecs_null();
    if (!get_handle(&args, &e)) return;
    float y_off = 0.0f, linger = 0.0f;
    char state_buf[16] = {0};
    int consumed = 0;
    if (sscanf(args, "%f %f %15s %n", &y_off, &linger, state_buf, &consumed) < 2) return;
    const char* text = args + consumed;
    text = skip_ws(text);
    int i = ent_index_checked(e);
    if (i < 0 || !(ecs_mask[i] & CMP_MASK(CMP_BILLBOARD))) {
        dbgcmd_replyf("entity_billboard: %u:%u -> none (no billboard component)\n", e.idx, e.gen);
        return;
    }

    if (*text != '\0') {
        strncpy(cmp_billboard[i].text, text, sizeof(cmp_billboard[i].text) - 1);
        cmp_billboard[i].text[sizeof(cmp_billboard[i].text) - 1] = '\0';
    }
    cmp_billboard[i].y_offset = y_off;
    cmp_billboard[i].linger   = linger;
    cmp_billboard[i].state    = parse_billboard_state(state_buf, cmp_billboard[i].state);
    dbgcmd_replyf("entity_billboard: set %u:%u -> text=\"%.24s\" y_off=%.1f linger=%.1f state=%s\n",
           e.idx, e.gen, cmp_billboard[i].text, y_off, linger, billboard_state_short(cmp_billboard[i].state));
}

static void handle_get_entity_billboard(const char* args)
{
    if (!args) return;
    ecs_entity_t e = ecs_null();
    if (!get_handle(&args, &e)) return;
    int i = ent_index_checked(e);
    if (i < 0 || !(ecs_mask[i] & CMP_MASK(CMP_BILLBOARD))) {
        dbgcmd_replyf("entity_billboard: %u:%u -> none\n", e.idx, e.gen);
        return;
    }
    const cmp_billboard_t* b = &cmp_billboard[i];
    dbgcmd_replyf("entity_billboard: %u:%u -> text=\"%.24s\" y_off=%.1f linger=%.1f state=%s\n",
           e.idx, e.gen, b->text, b->y_offset, b->linger, billboard_state_short(b->state));
}

static void handle_set_entity_sprite_rotation(const char* args)
{
    if (!args) return;
    ecs_entity_t e = ecs_null();
    if (!get_handle(&args, &e)) return;
    float rotation_deg = 0.0f;
    if (sscanf(args, "%f", &rotation_deg) != 1) return;

    int i = ent_index_checked(e);
    if (i < 0 || !(ecs_mask[i] & CMP_MASK(CMP_SPR))) {
        dbgcmd_replyf("entity_sprite_rotation: %u:%u -> none\n", e.idx, e.gen);
        return;
    }

    cmp_spr[i].rotation_deg = rotation_deg;
    dbgcmd_replyf("entity_sprite_rotation: set %u:%u -> %.2f\n", e.idx, e.gen, cmp_spr[i].rotation_deg);
}

static void handle_get_entity_sprite_rotation(const char* args)
{
    if (!args) return;
    ecs_entity_t e = ecs_null();
    if (!get_handle(&args, &e)) return;
    int i = ent_index_checked(e);
    if (i < 0 || !(ecs_mask[i] & CMP_MASK(CMP_SPR))) {
        dbgcmd_replyf("entity_sprite_rotation: %u:%u -> none\n", e.idx, e.gen);
        return;
    }

    dbgcmd_replyf("entity_sprite_rotation: %u:%u -> %.2f\n", e.idx, e.gen, cmp_spr[i].rotation_deg);
}

static void handle_get_entity_anim(const char* args)
{
    if (!args) return;
    ecs_entity_t e = ecs_null();
    if (!get_handle(&args, &e)) return;
    int i = ent_index_checked(e);
    if (i < 0 || !(ecs_mask[i] & CMP_MASK(CMP_ANIM))) {
        dbgcmd_replyf("entity_anim: %u:%u -> none\n", e.idx, e.gen);
        return;
    }

    const cmp_anim_t* a = &cmp_anim[i];
    const char* anim_name = "";
    if (a->current_anim >= 0 && a->current_anim < a->anim_count) {
        anim_name = a->anim_names[a->current_anim];
    }

    dbgcmd_replyf(
        "entity_anim: %u:%u -> anim=%d/%d name=\"%s\" frame=%d t=%.3f\n",
        e.idx, e.gen,
        a->current_anim, a->anim_count,
        anim_name,
        a->frame_index, a->current_time);
}

static void handle_set_anim_log(const char* args)
{
    if (!args) {
        dbgcmd_replyf("usage: set anim_log <entity_name|idx gen> <0|1>\n");
        return;
    }

    ecs_entity_t e = ecs_null();
    if (!get_handle(&args, &e)) {
        dbgcmd_replyf("usage: set anim_log <entity_name|idx gen> <0|1>\n");
        return;
    }

    int enabled = 0;
    if (sscanf(args, "%d", &enabled) != 1) {
        dbgcmd_replyf("usage: set anim_log <entity_name|idx gen> <0|1>\n");
        return;
    }

    ecs_anim_debug_set_log_target(e, enabled != 0);
    dbgcmd_replyf("anim_log: %s for %u:%u\n",
                  (enabled != 0) ? "enabled" : "disabled",
                  e.idx, e.gen);
}

static void handle_get_anim_log(const char* args)
{
    (void)args;
    ecs_entity_t target = ecs_null();
    bool enabled = ecs_anim_debug_get_log_target(&target);
    if (!enabled) {
        dbgcmd_replyf("anim_log: disabled\n");
        return;
    }

    dbgcmd_replyf("anim_log: enabled target=%u:%u\n", target.idx, target.gen);
}

void debug_command_register_ecs(void)
{
    dbgcmd_register_run("ecs_details_log", handle_get_ecs_details);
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
    dbgcmd_register_set("entity_sprite_rotation", handle_set_entity_sprite_rotation);
    dbgcmd_register_get("entity_sprite_rotation", handle_get_entity_sprite_rotation);
    dbgcmd_register_get("entity_anim", handle_get_entity_anim);
    dbgcmd_register_set("anim_log", handle_set_anim_log);
    dbgcmd_register_get("anim_log", handle_get_anim_log);
}

#endif
