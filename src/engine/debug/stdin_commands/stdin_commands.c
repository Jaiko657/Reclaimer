#include "engine/debug/stdin_commands/stdin_commands.h"

#if DEBUG_BUILD && defined(__linux__)

#include "engine/debug/debug_commands/debug_command_registry.h"
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <stdatomic.h>
#include <unistd.h>
#include <fcntl.h>
#include <poll.h>

static pthread_t s_stdin_thread = 0;
static _Atomic(int) s_shutdown_flag = 0;

static void* stdin_reader_thread(void* arg)
{
    (void)arg;
    char line[512];
    struct pollfd pfd = { .fd = STDIN_FILENO, .events = POLLIN };

    while (!atomic_load(&s_shutdown_flag)) {
        if (poll(&pfd, 1, 50) <= 0) continue;

        if (!fgets(line, sizeof(line), stdin)) continue;

        char* p = line;
        while (*p && isspace((unsigned char)*p)) ++p;
        int len = strlen(p);
        while (len > 0 && isspace((unsigned char)p[len - 1])) len--;
        if (len > 0 && p[0] != '#') {
            p[len] = '\0';
            debug_command(p);
            fflush(stdout);
        }
    }
    return NULL;
}

void debug_stdin_init(void)
{
    pthread_create(&s_stdin_thread, NULL, stdin_reader_thread, NULL);
}

void debug_stdin_shutdown(void)
{
    if (!s_stdin_thread) return;
    atomic_store(&s_shutdown_flag, 1);
    pthread_join(s_stdin_thread, NULL);
}

#endif
