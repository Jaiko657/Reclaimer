#ifndef CONFIG_FACTORY_H
#define CONFIG_FACTORY_H

#include "dungeon.h"

#ifdef __cplusplus
extern "C" {
#endif

#define CONFIG_FACTORY_DEFAULT_MIN_LEVEL 1
#define CONFIG_FACTORY_DEFAULT_MAX_LEVEL 20

int config_factory_clamp_level(int level);
DungeonConfig config_factory_base_config(void);
DungeonConfig config_factory_config_for_level(int level);

#ifdef __cplusplus
}
#endif

#endif // CONFIG_FACTORY_H
