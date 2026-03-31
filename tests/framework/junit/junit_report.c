#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif

#include "junit_report.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef enum {
    JUNIT_CASE_PASS = 0,
    JUNIT_CASE_FAIL = 1,
    JUNIT_CASE_SKIP = 2,
} Junit_Case_Status;

typedef struct {
    char *file;
    int line;
    char *name;
    char *message;
    Junit_Case_Status status;
} Junit_Case;

typedef struct {
    Junit_Case *items;
    size_t count;
    size_t cap;
} Junit_Cases;

typedef struct {
    bool seen;
    int tests;
    int failures;
    int ignored;
} Unity_Summary;

static void set_err(char *err_buf, size_t err_buf_size, const char *msg)
{
    if (!err_buf || err_buf_size == 0) return;
    snprintf(err_buf, err_buf_size, "%s", msg ? msg : "unknown error");
}

static char *xstrndup(const char *s, size_t n)
{
    char *copy = (char *)malloc(n + 1);
    if (!copy) return NULL;
    if (n > 0) memcpy(copy, s, n);
    copy[n] = '\0';
    return copy;
}

static char *xstrdup(const char *s)
{
    if (!s) return NULL;
    return xstrndup(s, strlen(s));
}

static void cases_free(Junit_Cases *cases)
{
    if (!cases) return;
    for (size_t i = 0; i < cases->count; ++i) {
        free(cases->items[i].file);
        free(cases->items[i].name);
        free(cases->items[i].message);
    }
    free(cases->items);
    cases->items = NULL;
    cases->count = 0;
    cases->cap = 0;
}

static bool cases_push(
    Junit_Cases *cases,
    const char *file,
    int line,
    const char *name,
    Junit_Case_Status status,
    const char *message
)
{
    if (cases->count >= cases->cap) {
        size_t new_cap = (cases->cap == 0) ? 32 : (cases->cap * 2);
        Junit_Case *new_items = (Junit_Case *)realloc(cases->items, new_cap * sizeof(*new_items));
        if (!new_items) return false;
        cases->items = new_items;
        cases->cap = new_cap;
    }

    char *file_copy = xstrdup(file ? file : "");
    char *name_copy = xstrdup(name ? name : "");
    char *message_copy = xstrdup(message ? message : "");
    if (!file_copy || !name_copy || !message_copy) {
        free(file_copy);
        free(name_copy);
        free(message_copy);
        return false;
    }

    Junit_Case *c = &cases->items[cases->count++];
    c->file = file_copy;
    c->line = line;
    c->name = name_copy;
    c->message = message_copy;
    c->status = status;
    return true;
}

static void trim_trailing_cr(char *line)
{
    size_t n = strlen(line);
    while (n > 0 && (line[n - 1] == '\r' || line[n - 1] == '\n')) {
        line[--n] = '\0';
    }
}

static bool parse_unity_summary_line(const char *line, Unity_Summary *summary)
{
    int tests = 0;
    int fails = 0;
    int ignored = 0;
    if (sscanf(line, " %d Tests %d Failures %d Ignored", &tests, &fails, &ignored) == 3) {
        summary->seen = true;
        summary->tests = tests;
        summary->failures = fails;
        summary->ignored = ignored;
        return true;
    }
    return false;
}

static bool parse_unity_case_line(const char *line, Junit_Cases *cases)
{
    const char *p1 = strchr(line, ':');
    if (!p1) return false;
    const char *p2 = strchr(p1 + 1, ':');
    if (!p2) return false;
    const char *p3 = strchr(p2 + 1, ':');
    if (!p3) return false;

    const char *p4 = strchr(p3 + 1, ':');

    char *file = xstrndup(line, (size_t)(p1 - line));
    char *line_str = xstrndup(p1 + 1, (size_t)(p2 - (p1 + 1)));
    char *name = xstrndup(p2 + 1, (size_t)(p3 - (p2 + 1)));
    char *status = p4
        ? xstrndup(p3 + 1, (size_t)(p4 - (p3 + 1)))
        : xstrdup(p3 + 1);
    const char *msg = p4 ? (p4 + 1) : "";

    if (!file || !line_str || !name || !status) {
        free(file);
        free(line_str);
        free(name);
        free(status);
        return false;
    }

    int line_no = atoi(line_str);
    Junit_Case_Status out_status;
    bool matched = true;
    if (strcmp(status, "PASS") == 0) {
        out_status = JUNIT_CASE_PASS;
    } else if (strcmp(status, "FAIL") == 0) {
        out_status = JUNIT_CASE_FAIL;
    } else if (strcmp(status, "IGNORE") == 0 || strcmp(status, "IGNORED") == 0) {
        out_status = JUNIT_CASE_SKIP;
    } else {
        matched = false;
    }

    bool ok = false;
    if (matched) {
        ok = cases_push(cases, file, line_no, name, out_status, msg);
    }

    free(file);
    free(line_str);
    free(name);
    free(status);
    return ok;
}

static void write_xml_escaped(FILE *f, const char *s)
{
    if (!s) return;
    for (const char *p = s; *p; ++p) {
        switch (*p) {
            case '&': fputs("&amp;", f); break;
            case '<': fputs("&lt;", f); break;
            case '>': fputs("&gt;", f); break;
            case '"': fputs("&quot;", f); break;
            case '\'': fputs("&apos;", f); break;
            default: fputc(*p, f); break;
        }
    }
}

bool junit_report_write_from_unity_output(
    const char *suite_name,
    const char *unity_output,
    int suite_rc,
    const char *xml_path,
    char *err_buf,
    size_t err_buf_size
)
{
    if (!suite_name || !xml_path) {
        set_err(err_buf, err_buf_size, "invalid junit args");
        return false;
    }

    const char *output = unity_output ? unity_output : "";
    char *scratch = xstrdup(output);
    if (!scratch) {
        set_err(err_buf, err_buf_size, "oom duplicating unity output");
        return false;
    }

    Junit_Cases cases = {0};
    Unity_Summary summary = {0};

    char *line = scratch;
    while (line && *line) {
        char *next = strchr(line, '\n');
        if (next) {
            *next = '\0';
            next++;
        }
        trim_trailing_cr(line);

        if (!parse_unity_summary_line(line, &summary)) {
            (void)parse_unity_case_line(line, &cases);
        }
        line = next;
    }

    int parsed_tests = (int)cases.count;
    int parsed_failures = 0;
    int parsed_skipped = 0;
    for (size_t i = 0; i < cases.count; ++i) {
        if (cases.items[i].status == JUNIT_CASE_FAIL) parsed_failures++;
        if (cases.items[i].status == JUNIT_CASE_SKIP) parsed_skipped++;
    }

    /* Treat summary failures/ignored as authoritative.
       Test-case line parsing can undercount tests when stderr logs interleave
       with Unity's per-test stdout lines, but that should not fail the suite
       if pass/fail/ignored totals still match. */
    bool summary_mismatch = summary.seen &&
        (summary.failures != parsed_failures ||
         summary.ignored != parsed_skipped);

    bool need_synthetic_fail = (suite_rc != 0) || !summary.seen || summary_mismatch;
    if (need_synthetic_fail) {
        char msg[512];
        int wrote = snprintf(
            msg,
            sizeof(msg),
            "suite runtime issue: rc=%d, summary_seen=%s, summary_mismatch=%s, parsed={tests=%d failures=%d skipped=%d}",
            suite_rc,
            summary.seen ? "true" : "false",
            summary_mismatch ? "true" : "false",
            parsed_tests,
            parsed_failures,
            parsed_skipped
        );
        if (summary.seen) {
            size_t used = (wrote < 0) ? 0u : (size_t)wrote;
            if (used >= sizeof(msg)) used = sizeof(msg) - 1;
            snprintf(
                msg + used,
                sizeof(msg) - used,
                ", summary={tests=%d failures=%d ignored=%d}",
                summary.tests,
                summary.failures,
                summary.ignored
            );
        }
        if (!cases_push(
                &cases,
                "",
                0,
                "__suite_runtime_failure__",
                JUNIT_CASE_FAIL,
                msg
            )) {
            cases_free(&cases);
            free(scratch);
            set_err(err_buf, err_buf_size, "oom adding synthetic failure case");
            return false;
        }
    }

    int total_tests = (int)cases.count;
    int total_failures = 0;
    int total_skipped = 0;
    for (size_t i = 0; i < cases.count; ++i) {
        if (cases.items[i].status == JUNIT_CASE_FAIL) total_failures++;
        if (cases.items[i].status == JUNIT_CASE_SKIP) total_skipped++;
    }

    FILE *f = fopen(xml_path, "wb");
    if (!f) {
        cases_free(&cases);
        free(scratch);
        set_err(err_buf, err_buf_size, "failed to open junit xml output");
        return false;
    }

    fprintf(f, "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n");
    fprintf(f, "<testsuites>\n");
    fprintf(f, "  <testsuite name=\"");
    write_xml_escaped(f, suite_name);
    fprintf(f, "\" tests=\"%d\" failures=\"%d\" skipped=\"%d\">\n", total_tests, total_failures, total_skipped);

    for (size_t i = 0; i < cases.count; ++i) {
        const Junit_Case *c = &cases.items[i];
        fprintf(f, "    <testcase classname=\"");
        write_xml_escaped(f, suite_name);
        fprintf(f, "\" name=\"");
        write_xml_escaped(f, c->name);
        fprintf(f, "\"");
        if (c->file && c->file[0] != '\0') {
            fprintf(f, " file=\"");
            write_xml_escaped(f, c->file);
            fprintf(f, "\"");
        }
        if (c->line > 0) {
            fprintf(f, " line=\"%d\"", c->line);
        }
        fprintf(f, ">");

        if (c->status == JUNIT_CASE_FAIL) {
            fprintf(f, "<failure message=\"");
            write_xml_escaped(f, c->message);
            fprintf(f, "\">");
            write_xml_escaped(f, c->message);
            fprintf(f, "</failure>");
        } else if (c->status == JUNIT_CASE_SKIP) {
            fprintf(f, "<skipped");
            if (c->message && c->message[0] != '\0') {
                fprintf(f, " message=\"");
                write_xml_escaped(f, c->message);
                fprintf(f, "\"");
            }
            fprintf(f, "/>");
        }

        fprintf(f, "</testcase>\n");
    }

    fprintf(f, "    <system-out>");
    write_xml_escaped(f, output);
    fprintf(f, "</system-out>\n");
    fprintf(f, "  </testsuite>\n");
    fprintf(f, "</testsuites>\n");

    fclose(f);
    cases_free(&cases);
    free(scratch);
    return true;
}
