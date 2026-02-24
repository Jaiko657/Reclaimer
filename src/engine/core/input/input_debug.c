#if DEBUG_BUILD

#include "engine/core/input/input.h"
#include "engine/core/input/input_trace.h"
#include "engine/debug/debug_commands/debug_command_registry.h"

#include <stdio.h>
#include <string.h>

static const char* input_key_name_or_number(input_key key, char* buf, size_t buf_size)
{
    const char* name = input_key_name(key);
    if (name) return name;
    snprintf(buf, buf_size, "%d", (int)key);
    return buf;
}

static const char* copy_token(char* dst, size_t dst_size, const char* src)
{
    (void)dst_size;
    int consumed = 0;
    if (!src || sscanf(src, "%63s%n", dst, &consumed) != 1 || consumed <= 0) {
        return NULL;
    }
    return skip_ws(src + consumed);
}

static bool parse_action_and_key(const char* args, input_action* out_action, input_key* out_keycode)
{
    char action_name[64] = {0};
    char key_name[64] = {0};
    const char* next = copy_token(action_name, sizeof(action_name), skip_ws(args));
    if (!next || !out_action || !out_keycode) return false;
    next = copy_token(key_name, sizeof(key_name), next);
    if (!next) return false;

    input_action act = input_action_from_name(action_name);
    input_key keycode = INPUT_KEY_INVALID;
    if (act == INPUT_ACTION_INVALID || !input_key_from_name(key_name, &keycode)) {
        return false;
    }

    *out_action = act;
    *out_keycode = keycode;
    return true;
}

static void print_action_bindings(void)
{
    for (int i = 0; i < input_action_count(); ++i) {
        input_action act = (input_action)i;
        const char* action_name = input_action_name(act);
        int binding_count = input_binding_count(act);
        dbgcmd_replyf("%s=", action_name ? action_name : "(unknown)");
        for (int j = 0; j < binding_count; ++j) {
            char key_num[16];
            if (j > 0) dbgcmd_replyf(",");
            dbgcmd_replyf("%s", input_key_name_or_number(input_binding_code(act, j), key_num, sizeof(key_num)));
        }
        dbgcmd_replyf("\n");
    }
}

static void print_keymap(void)
{
    input_key seen_codes[INPUT_MAX_ACTIONS * 6];
    int seen_count = 0;

    for (int i = 0; i < input_action_count(); ++i) {
        input_action act = (input_action)i;
        for (int j = 0; j < input_binding_count(act); ++j) {
            input_key code = input_binding_code(act, j);
            bool already_seen = false;
            for (int k = 0; k < seen_count; ++k) {
                if (seen_codes[k] == code) {
                    already_seen = true;
                    break;
                }
            }
            if (already_seen) continue;
            seen_codes[seen_count++] = code;
        }
    }

    for (int i = 0; i < seen_count; ++i) {
        char key_num[16];
        input_key code = seen_codes[i];
        bool first = true;
        dbgcmd_replyf("%s -> ", input_key_name_or_number(code, key_num, sizeof(key_num)));
        for (int j = 0; j < input_action_count(); ++j) {
            input_action act = (input_action)j;
            for (int k = 0; k < input_binding_count(act); ++k) {
                if (input_binding_code(act, k) != code) continue;
                dbgcmd_replyf("%s%s", first ? "" : ", ", input_action_name(act));
                first = false;
                break;
            }
        }
        dbgcmd_replyf("\n");
    }

    if (seen_count == 0) {
        dbgcmd_replyf("(no input bindings)\n");
    }
}

static void handle_run_input_bindings(const char* args)
{
    (void)args;
    print_action_bindings();
}

static void handle_run_input_keymap(const char* args)
{
    (void)args;
    print_keymap();
}

static void handle_run_input_bind(const char* args)
{
    input_action act = INPUT_ACTION_INVALID;
    input_key keycode = INPUT_KEY_INVALID;
    char key_num[16];

    if (!parse_action_and_key(args, &act, &keycode)) {
        dbgcmd_replyf("usage: run input_bind <ACTION> <KEY>\n");
        return;
    }

    input_bind(act, keycode);
    if (!input_save_bindings_now()) {
        dbgcmd_replyf("failed to save input bindings\n");
        return;
    }
    dbgcmd_replyf("bound %s -> %s\n", input_action_name(act), input_key_name_or_number(keycode, key_num, sizeof(key_num)));
}

static void handle_run_input_unbind(const char* args)
{
    input_action act = INPUT_ACTION_INVALID;
    input_key keycode = INPUT_KEY_INVALID;
    char key_num[16];

    if (!parse_action_and_key(args, &act, &keycode)) {
        dbgcmd_replyf("usage: run input_unbind <ACTION> <KEY>\n");
        return;
    }

    if (!input_unbind(act, keycode)) {
        dbgcmd_replyf("no binding: %s -> %s\n", input_action_name(act), input_key_name_or_number(keycode, key_num, sizeof(key_num)));
        return;
    }

    if (!input_save_bindings_now()) {
        dbgcmd_replyf("failed to save input bindings\n");
        return;
    }
    dbgcmd_replyf("unbound %s -> %s\n", input_action_name(act), input_key_name_or_number(keycode, key_num, sizeof(key_num)));
}

static void handle_run_input_clear(const char* args)
{
    char action_name[64] = {0};
    input_action act = INPUT_ACTION_INVALID;

    if (!copy_token(action_name, sizeof(action_name), skip_ws(args))) {
        dbgcmd_replyf("usage: run input_clear <ACTION>\n");
        return;
    }

    act = input_action_from_name(action_name);
    if (act == INPUT_ACTION_INVALID) {
        dbgcmd_replyf("unknown action: %s\n", action_name);
        return;
    }

    input_clear_bindings(act);
    if (!input_save_bindings_now()) {
        dbgcmd_replyf("failed to save input bindings\n");
        return;
    }
    dbgcmd_replyf("cleared %s\n", input_action_name(act));
}

static void handle_run_input_rebind(const char* args)
{
    char action_name[64] = {0};
    char key_list[128] = {0};
    input_key keycodes[6] = {0};
    int key_count = 0;
    const char* next = copy_token(action_name, sizeof(action_name), skip_ws(args));
    input_action act = INPUT_ACTION_INVALID;

    if (!next || sscanf(next, "%127[^\n]", key_list) != 1) {
        dbgcmd_replyf("usage: run input_rebind <ACTION> <KEY[,KEY...]>\n");
        return;
    }

    act = input_action_from_name(action_name);
    if (act == INPUT_ACTION_INVALID) {
        dbgcmd_replyf("unknown action: %s\n", action_name);
        return;
    }

    char* tok = key_list;
    while (tok && *tok) {
        char* comma = strchr(tok, ',');
        input_key keycode = INPUT_KEY_INVALID;
        if (comma) *comma = '\0';

        while (*tok == ' ' || *tok == '\t') tok++;
        char* end = tok + strlen(tok);
        while (end > tok && (end[-1] == ' ' || end[-1] == '\t')) {
            --end;
        }
        *end = '\0';

        if (!input_key_from_name(tok, &keycode)) {
            dbgcmd_replyf("unknown key: %s\n", tok);
            return;
        }
        if (key_count >= (int)(sizeof(keycodes) / sizeof(keycodes[0]))) {
            dbgcmd_replyf("too many keys for %s\n", action_name);
            return;
        }
        keycodes[key_count++] = keycode;

        if (!comma) break;
        tok = comma + 1;
    }

    input_clear_bindings(act);
    for (int i = 0; i < key_count; ++i) {
        input_bind(act, keycodes[i]);
    }

    if (!input_save_bindings_now()) {
        dbgcmd_replyf("failed to save input bindings\n");
        return;
    }
    dbgcmd_replyf("rebound %s\n", input_action_name(act));
}

static void handle_run_input_save(const char* args)
{
    (void)args;
    if (!input_save_bindings_now()) {
        dbgcmd_replyf("failed to save input bindings\n");
        return;
    }
    dbgcmd_replyf("saved input bindings\n");
}

#if !defined(BACKEND_HEADLESS)
static void handle_run_input_record_start(const char* args)
{
    const char* path = skip_ws(args);
    if (!path || !*path) {
        dbgcmd_replyf("usage: run input_record_start <path>\n");
        return;
    }

    input_trace_close_replay();
    if (!input_trace_open_record(path)) {
        dbgcmd_replyf("failed to start input recording: %s\n", path);
        return;
    }
}
#endif

static void handle_run_input_record_stop(const char* args)
{
    (void)args;
    input_trace_close_record();
    dbgcmd_replyf("input recording stopped\n");
}

static void handle_run_input_replay_start(const char* args)
{
    const char* path = skip_ws(args);
    if (!path || !*path) {
        dbgcmd_replyf("usage: run input_replay_start <path>\n");
        return;
    }

    input_trace_close_record();
    if (!input_trace_open_replay(path)) {
        dbgcmd_replyf("failed to start input replay: %s\n", path);
        return;
    }
}

static void handle_run_input_replay_stop(const char* args)
{
    (void)args;
    input_trace_close_replay();
    dbgcmd_replyf("input replay stopped\n");
}

void debug_command_register_input(void)
{
    dbgcmd_register_run("input_bindings", handle_run_input_bindings);
    dbgcmd_register_run("input_keymap", handle_run_input_keymap);
    dbgcmd_register_run("input_bind", handle_run_input_bind);
    dbgcmd_register_run("input_unbind", handle_run_input_unbind);
    dbgcmd_register_run("input_clear", handle_run_input_clear);
    dbgcmd_register_run("input_rebind", handle_run_input_rebind);
    dbgcmd_register_run("input_save", handle_run_input_save);
#if !defined(BACKEND_HEADLESS)
    dbgcmd_register_run("input_record_start", handle_run_input_record_start);
#endif
    dbgcmd_register_run("input_record_stop", handle_run_input_record_stop);
    dbgcmd_register_run("input_replay_start", handle_run_input_replay_start);
    dbgcmd_register_run("input_replay_stop", handle_run_input_replay_stop);
}

#endif
