#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif

#include "engine/services/effects/fx_preset_xml.h"
#include "engine/services/effects/fx_anim_library.h"
#include "engine/core/logger/logger.h"
#include "xml.h"

#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

static char* xml_string_dup(struct xml_string* xs)
{
    if (!xs) return NULL;
    size_t len = xml_string_length(xs);
    char* buf = (char*)malloc(len + 1);
    if (!buf) return NULL;
    xml_string_copy(xs, (uint8_t*)buf, len);
    buf[len] = '\0';
    return buf;
}

static bool node_name_is(struct xml_node* node, const char* name)
{
    struct xml_string* ns = xml_node_name(node);
    if (!ns || !name) return false;
    size_t len = xml_string_length(ns);
    char* tmp = (char*)malloc(len + 1);
    if (!tmp) return false;
    xml_string_copy(ns, (uint8_t*)tmp, len);
    tmp[len] = '\0';
    bool eq = (strcmp(tmp, name) == 0);
    free(tmp);
    return eq;
}

static char* node_attr_strdup(struct xml_node* node, const char* name)
{
    if (!node || !name) return NULL;
    size_t n_attr = xml_node_attributes(node);
    for (size_t i = 0; i < n_attr; ++i) {
        struct xml_string* an = xml_node_attribute_name(node, i);
        if (!an) continue;
        size_t alen = xml_string_length(an);
        char* tmp = (char*)malloc(alen + 1);
        if (!tmp) return NULL;
        xml_string_copy(an, (uint8_t*)tmp, alen);
        tmp[alen] = '\0';
        bool match = (strcmp(tmp, name) == 0);
        free(tmp);
        if (!match) continue;
        struct xml_string* av = xml_node_attribute_content(node, i);
        return xml_string_dup(av);
    }
    return NULL;
}

static bool parse_int_attr_required(struct xml_node* node, const char* name, int* out)
{
    char* s = node_attr_strdup(node, name);
    if (!s) {
        LOGC(LOGCAT_REND, LOG_LVL_WARN, "fx_preset_xml: missing required int attr '%s'", name);
        return false;
    }
    errno = 0;
    char* end = NULL;
    long v = strtol(s, &end, 10);
    bool ok = (end != s && *end == '\0' && errno == 0 && v >= INT_MIN && v <= INT_MAX);
    free(s);
    if (!ok) {
        LOGC(LOGCAT_REND, LOG_LVL_WARN, "fx_preset_xml: bad int attr '%s'", name);
        return false;
    }
    if (out) *out = (int)v;
    return true;
}

static bool parse_int_attr_optional(struct xml_node* node, const char* name, int* out, int def_val)
{
    char* s = node_attr_strdup(node, name);
    if (!s) {
        if (out) *out = def_val;
        return true;
    }
    errno = 0;
    char* end = NULL;
    long v = strtol(s, &end, 10);
    bool ok = (end != s && *end == '\0' && errno == 0 && v >= INT_MIN && v <= INT_MAX);
    free(s);
    if (!ok) {
        LOGC(LOGCAT_REND, LOG_LVL_WARN, "fx_preset_xml: bad int attr '%s'", name);
        return false;
    }
    if (out) *out = (int)v;
    return true;
}

static bool parse_float_attr(struct xml_node* node, const char* name, float* out, float default_val, bool has_default)
{
    char* s = node_attr_strdup(node, name);
    if (!s) {
        if (has_default && out) *out = default_val;
        return has_default;
    }
    errno = 0;
    char* end = NULL;
    float v = strtof(s, &end);
    bool ok = (end != s && *end == '\0' && errno == 0);
    free(s);
    if (!ok) {
        LOGC(LOGCAT_REND, LOG_LVL_WARN, "fx_preset_xml: bad float attr '%s'", name);
        return false;
    }
    if (out) *out = v;
    return true;
}

static bool parse_renderstyle_painters_attr(struct xml_node* node, bool* out_render_painters)
{
    if (out_render_painters) *out_render_painters = false;
    char* s = node_attr_strdup(node, "renderstyle");
    if (!s) return true;
    bool ok = true;
    if (strcmp(s, "painters") == 0) {
        if (out_render_painters) *out_render_painters = true;
    } else {
        LOGC(LOGCAT_REND, LOG_LVL_WARN, "fx_preset_xml: unknown renderstyle '%s' (expected 'painters')", s);
        ok = false;
    }
    free(s);
    return ok;
}

/* Fills *out_desc; *out_tex_strdup must be freed by caller on success. */
static bool parse_sprite_anim_desc_from_node(struct xml_node* node, fx_sprite_anim_desc_t* out_desc, char** out_tex_strdup)
{
    if (!node || !out_desc || !out_tex_strdup) return false;
    *out_tex_strdup = NULL;

    char* texture = node_attr_strdup(node, "texture");
    if (!texture || !texture[0]) {
        LOGC(LOGCAT_REND, LOG_LVL_ERROR, "fx_preset_xml: texture required");
        free(texture);
        return false;
    }

    int frame_w = 0, frame_h = 0, frame_count = 0;
    float fps = 0.0f;
    if (!parse_int_attr_required(node, "frame_w", &frame_w) || frame_w <= 0 ||
        !parse_int_attr_required(node, "frame_h", &frame_h) || frame_h <= 0 ||
        !parse_int_attr_required(node, "frame_count", &frame_count) || frame_count <= 0 ||
        !parse_float_attr(node, "fps", &fps, 0.0f, false) || fps <= 0.0f) {
        LOGC(LOGCAT_REND, LOG_LVL_ERROR, "fx_preset_xml: invalid frame/fps");
        free(texture);
        return false;
    }

    int start_col = 0, start_row = 0;
    if (!parse_int_attr_optional(node, "start_col", &start_col, 0) ||
        !parse_int_attr_optional(node, "start_row", &start_row, 0)) {
        free(texture);
        return false;
    }

    float ox = 0.0f, oy = 0.0f;
    (void)parse_float_attr(node, "origin_x", &ox, 0.0f, true);
    (void)parse_float_attr(node, "origin_y", &oy, 0.0f, true);

    float rot = 0.0f;
    (void)parse_float_attr(node, "rotation_deg", &rot, 0.0f, true);

    bool render_painters = false;
    if (!parse_renderstyle_painters_attr(node, &render_painters)) {
        free(texture);
        return false;
    }
    float painter_offset = 0.0f;
    if (!parse_float_attr(node, "painteroffset", &painter_offset, 0.0f, true)) {
        free(texture);
        return false;
    }

    float tr = 1.0f, tg = 1.0f, tb = 1.0f, ta = 1.0f;
    (void)parse_float_attr(node, "tint_r", &tr, 1.0f, true);
    (void)parse_float_attr(node, "tint_g", &tg, 1.0f, true);
    (void)parse_float_attr(node, "tint_b", &tb, 1.0f, true);
    (void)parse_float_attr(node, "tint_a", &ta, 1.0f, true);

    *out_desc = (fx_sprite_anim_desc_t){
        .texture_path = texture,
        .texture = TEX_HANDLE_INVALID,
        .use_existing_texture = false,
        .render_painters = render_painters,
        .painter_offset = painter_offset,
        .frame_w = frame_w,
        .frame_h = frame_h,
        .start_col = start_col,
        .start_row = start_row,
        .frame_count = frame_count,
        .fps = fps,
        .pos = { 0.0f, 0.0f },
        .origin = { .x = ox, .y = oy },
        .rotation_deg = rot,
        .tint = { .r = tr, .g = tg, .b = tb, .a = ta },
    };
    *out_tex_strdup = texture;
    return true;
}

static struct xml_document* load_xml_document(const char* path)
{
    FILE* f = fopen(path, "rb");
    if (!f) return NULL;

    if (fseek(f, 0, SEEK_END) != 0) {
        fclose(f);
        return NULL;
    }
    long len = ftell(f);
    if (len < 0) {
        fclose(f);
        return NULL;
    }
    if (fseek(f, 0, SEEK_SET) != 0) {
        fclose(f);
        return NULL;
    }

    size_t n = (size_t)len;
    char* buf = (char*)malloc(n + 1);
    if (!buf) {
        fclose(f);
        return NULL;
    }
    size_t read = fread(buf, 1, n, f);
    fclose(f);
    buf[read] = '\0';
    n = read;

    size_t offset = 0;
    if (n >= 3 && (unsigned char)buf[0] == 0xEF && (unsigned char)buf[1] == 0xBB && (unsigned char)buf[2] == 0xBF) {
        offset = 3;
    }
    if (n > offset + 5 && strncmp(buf + offset, "<?xml", 5) == 0) {
        char* pi_end = strstr(buf + offset, "?>");
        if (pi_end) {
            offset = (size_t)((pi_end - buf) + 2);
        }
    }

    size_t trimmed = (offset <= n) ? (n - offset) : 0;
    if (trimmed == 0) {
        free(buf);
        return NULL;
    }
    char* clean = (char*)malloc(trimmed);
    if (!clean) {
        free(buf);
        return NULL;
    }
    memcpy(clean, buf + offset, trimmed);
    free(buf);

    return xml_parse_document((uint8_t*)clean, trimmed);
}

static bool register_single_fx_sprite_anim(struct xml_node* root, const char* path)
{
    char* id = node_attr_strdup(root, "id");
    if (!id || !id[0]) {
        LOGC(LOGCAT_REND, LOG_LVL_ERROR, "fx_preset_xml: id required on fx_sprite_anim in '%s'", path);
        free(id);
        return false;
    }

    fx_sprite_anim_desc_t desc;
    char* tex = NULL;
    if (!parse_sprite_anim_desc_from_node(root, &desc, &tex)) {
        free(id);
        return false;
    }

    bool ok = fx_anim_library_register(id, &desc);
    free(tex);
    free(id);
    if (!ok) {
        LOGC(LOGCAT_REND, LOG_LVL_ERROR, "fx_preset_xml: register failed for '%s'", path);
    }
    return ok;
}

static void free_texture_list(char** tex_frees, size_t n)
{
    if (!tex_frees) return;
    for (size_t i = 0; i < n; ++i) {
        free(tex_frees[i]);
        tex_frees[i] = NULL;
    }
}

static bool register_fx_sprite_anim_group(struct xml_node* root, const char* path)
{
    char* id = node_attr_strdup(root, "id");
    if (!id || !id[0]) {
        free(id);
        id = node_attr_strdup(root, "name");
    }
    if (!id || !id[0]) {
        LOGC(LOGCAT_REND, LOG_LVL_ERROR,
             "fx_preset_xml: fx_sprite_anim_group needs id or name in '%s'", path);
        free(id);
        return false;
    }

    size_t n_children = xml_node_children(root);
    size_t nvar = 0;
    for (size_t ci = 0; ci < n_children; ++ci) {
        struct xml_node* ch = xml_node_child(root, ci);
        if (ch && node_name_is(ch, "variation")) {
            ++nvar;
        }
    }

    if (nvar == 0) {
        LOGC(LOGCAT_REND, LOG_LVL_ERROR, "fx_preset_xml: fx_sprite_anim_group has no variation children in '%s'", path);
        free(id);
        return false;
    }

    fx_anim_library_variation_t* vars = (fx_anim_library_variation_t*)calloc(nvar, sizeof(fx_anim_library_variation_t));
    char** tex_frees = (char**)calloc(nvar, sizeof(char*));
    if (!vars || !tex_frees) {
        free(vars);
        free(tex_frees);
        free(id);
        LOGC(LOGCAT_REND, LOG_LVL_ERROR, "fx_preset_xml: alloc failed for '%s'", path);
        return false;
    }

    size_t n = 0;
    for (size_t ci = 0; ci < n_children; ++ci) {
        struct xml_node* ch = xml_node_child(root, ci);
        if (!ch || !node_name_is(ch, "variation")) continue;

        float w = 0.0f;
        if (!parse_float_attr(ch, "weight", &w, 0.0f, false) || w <= 0.0f) {
            LOGC(LOGCAT_REND, LOG_LVL_ERROR, "fx_preset_xml: variation needs positive weight in '%s'", path);
            free_texture_list(tex_frees, n);
            free(tex_frees);
            free(vars);
            free(id);
            return false;
        }

        fx_sprite_anim_desc_t desc;
        char* tex = NULL;
        if (!parse_sprite_anim_desc_from_node(ch, &desc, &tex)) {
            free_texture_list(tex_frees, n);
            free(tex_frees);
            free(vars);
            free(id);
            return false;
        }

        vars[n].weight = w;
        vars[n].desc = desc;
        tex_frees[n] = tex;
        ++n;
    }

    bool ok = fx_anim_library_register_variations(id, vars, n);
    free_texture_list(tex_frees, n);
    free(tex_frees);
    free(vars);
    free(id);

    if (!ok) {
        LOGC(LOGCAT_REND, LOG_LVL_ERROR, "fx_preset_xml: register_variations failed for '%s'", path);
    }
    return ok;
}

bool fx_preset_xml_load_and_register(const char* path)
{
    if (!path || !path[0]) return false;

    struct xml_document* doc = load_xml_document(path);
    if (!doc) {
        LOGC(LOGCAT_REND, LOG_LVL_ERROR, "fx_preset_xml: could not read/parse '%s'", path);
        return false;
    }

    struct xml_node* root = xml_document_root(doc);
    bool ok = false;
    if (root && node_name_is(root, "fx_sprite_anim")) {
        ok = register_single_fx_sprite_anim(root, path);
    } else if (root && node_name_is(root, "fx_sprite_anim_group")) {
        ok = register_fx_sprite_anim_group(root, path);
    } else {
        LOGC(LOGCAT_REND, LOG_LVL_ERROR,
             "fx_preset_xml: root must be fx_sprite_anim or fx_sprite_anim_group in '%s'", path);
        ok = false;
    }

    xml_document_free(doc, true);
    return ok;
}
