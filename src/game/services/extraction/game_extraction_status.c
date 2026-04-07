#include "game/services/extraction/game_extraction_status.h"

static extraction_status_t g_status = EXTRACTION_NOT_READY;

void game_extraction_status_init(void)   { g_status = EXTRACTION_NOT_READY; }
void game_extraction_status_shutdown(void) { g_status = EXTRACTION_NOT_READY; }
extraction_status_t game_extraction_status_get(void) { return g_status; }
void game_extraction_status_set(extraction_status_t s) { g_status = s; }
