#pragma once

#include "engine/ecs/ecs.h"
#include "game/services/navigation/location_point.h"

typedef enum {
    PERCEPT_EVENT_NONE = 0,
    PERCEPT_EVENT_SOUND_NOISE,
    PERCEPT_EVENT_SOUND_DOOR,
    PERCEPT_EVENT_SIGHT_TARGET_SEEN,
    PERCEPT_EVENT_SIGHT_TARGET_LOST,
    PERCEPT_EVENT_ALLY_REPORT,
} perception_event_type_t;

typedef struct {
    perception_event_type_t type; /* must be first */
    location_point_t        location;
    int                     room_hops;
    ecs_entity_t            source_entity; /* who caused the sound, or ecs_null() */
} perception_sound_noise_event_t;

typedef struct {
    perception_event_type_t type; /* must be first */
    int                     connector_id;
    ecs_entity_t            source_entity; /* who caused door state transition, or ecs_null() */
    location_point_t        location; /* door center */
} perception_sound_door_event_t;

typedef struct {
    perception_event_type_t type; /* must be first */
    ecs_entity_t            subject; /* entity seen, or ecs_null() */
    location_point_t        location;
} perception_sight_seen_event_t;

typedef struct {
    perception_event_type_t type; /* must be first */
    ecs_entity_t            subject; /* entity that was lost */
    location_point_t        last_location; /* last known position */
} perception_sight_lost_event_t;

typedef struct {
    perception_event_type_t type; /* must be first */
    ecs_entity_t            reporter; /* ally (drone) that reported */
    ecs_entity_t            subject; /* entity seen (player) */
    location_point_t        location; /* where they were seen */
} perception_ally_report_event_t;

typedef union {
    perception_event_type_t          type; /* overlap field for quick switch */
    perception_sound_noise_event_t   sound_noise;
    perception_sound_door_event_t    sound_door;
    perception_sight_seen_event_t    sight_seen;
    perception_sight_lost_event_t    sight_lost;
    perception_ally_report_event_t   ally_report;
} perception_event_t;
