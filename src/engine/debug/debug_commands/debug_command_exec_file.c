#include "engine/debug/debug_commands/debug_command_registry.h"

#if DEBUG_BUILD

#include <ctype.h>
#include <stdio.h>
#include <string.h>

static void trim_line(char* s)
{
    if (!s) return;
    size_t n = strlen(s);
    while (n > 0 && (s[n - 1] == '\n' || s[n - 1] == '\r' || s[n - 1] == ' ' || s[n - 1] == '\t')) {
        s[--n] = '\0';
    }

    size_t start = 0;
    while (s[start] && isspace((unsigned char)s[start])) start++;
    if (start > 0) memmove(s, s + start, strlen(s + start) + 1);
}

static void handle_run_exec_file(const char* args)
{
    char path[256] = {0};
    if (!args || sscanf(args, "%255s", path) != 1) {
        dbgcmd_replyf("usage: run exec_file <path>\n");
        return;
    }

    FILE* f = fopen(path, "r");
    if (!f) {
        dbgcmd_replyf("exec_file: failed to open '%s'\n", path);
        return;
    }

    char line[512];
    int line_no = 0;
    int executed = 0;
    while (fgets(line, sizeof(line), f)) {
        line_no++;
        trim_line(line);
        if (line[0] == '\0' || line[0] == '#') continue;
        debug_command(line);
        executed++;
    }

    fclose(f);
    dbgcmd_replyf("exec_file: ran %d command(s) from '%s'\n", executed, path);
}

void debug_command_register_exec_file(void)
{
    dbgcmd_register_run("exec_file", handle_run_exec_file);
}

#endif
