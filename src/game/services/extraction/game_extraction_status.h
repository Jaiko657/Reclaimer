#pragma once

typedef enum {
    EXTRACTION_NOT_READY = 0,
    EXTRACTION_READY,
} extraction_status_t;

void game_extraction_status_init(void);
void game_extraction_status_shutdown(void);
extraction_status_t game_extraction_status_get(void);
void game_extraction_status_set(extraction_status_t s);
