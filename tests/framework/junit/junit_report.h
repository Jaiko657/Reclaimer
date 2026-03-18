#pragma once

#include <stdbool.h>
#include <stddef.h>

bool junit_report_write_from_unity_output(
    const char *suite_name,
    const char *unity_output,
    int suite_rc,
    const char *xml_path,
    char *err_buf,
    size_t err_buf_size
);
