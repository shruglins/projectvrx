#ifndef VRX_WORLD_VRX_LAP_H
#define VRX_WORLD_VRX_LAP_H

/* Lap timing from the track checkpoints (S3c, D-S3-39/D-S3-40).
 *
 * Integer sim ticks only: no wall clock, no heap, no I/O. The caller owns
 * the state and calls vrx_lap_update once per sim tick, after
 * vrx_sim_step. Reads the track singleton, never writes it. */

#include <stdint.h>

#include "math/fx32.h"
#include "world/vrx_track.h"

/* A gate spans barrier to barrier, so a car scraping along the wall still
 * takes it (D-S3-34/D-S3-40). */
#define VRX_LAP_GATE_MARGIN    VRX_TRACK_BARRIER_MARGIN
/* Largest per-tick segment step that still counts as driving. */
#define VRX_LAP_MAX_STEP       8
/* Standing start: armed this close to the line, clock starts after this
 * much movement (m). */
#define VRX_LAP_START_ZONE     ((fx32)65536) /* 1.0 m */
#define VRX_LAP_START_MOVE     ((fx32)3277)  /* 0.05 m */

typedef enum vrx_lap_phase {
    VRX_LAP_UNSEEN = 0, /* no position sampled since init/restart */
    VRX_LAP_ARMED,      /* standing on the line, clock starts on movement */
    VRX_LAP_WAITING,    /* clock starts at the next forward line crossing */
    VRX_LAP_RUNNING
} vrx_lap_phase;

/* vrx_lap_update result. */
typedef enum vrx_lap_event {
    VRX_LAP_EVENT_NONE = 0,
    VRX_LAP_EVENT_STARTED,    /* clock (re)started, no lap counted */
    VRX_LAP_EVENT_CHECKPOINT, /* next gate taken in order */
    VRX_LAP_EVENT_COMPLETED   /* lap counted; the next one is running */
} vrx_lap_event;

typedef struct vrx_lap_state {
    uint32_t start_tick;      /* tick the running lap began */
    uint32_t current_ticks;   /* running lap time; 0 when not running */
    uint32_t last_ticks;      /* last completed lap; 0 = none */
    uint32_t best_ticks;      /* best completed lap; 0 = none */
    uint16_t laps_completed;  /* since init/restart */
    uint16_t next_checkpoint; /* gate expected next; 0 = finish line */
    int16_t segment;          /* nearest segment at the last update */
    uint8_t phase;            /* vrx_lap_phase */
    fx32 armed_position[3];   /* m; standing-start reference */
} vrx_lap_state;

/* Clear everything, last and best included. */
void vrx_lap_init(vrx_lap_state *lap);

/* Abandon the current lap (sim reset): keeps last and best only. */
void vrx_lap_restart(vrx_lap_state *lap);

/* Feed one sim tick. No-op (VRX_LAP_EVENT_NONE) without a track. */
vrx_lap_event vrx_lap_update(vrx_lap_state *lap, const fx32 position[3],
                             uint32_t tick);

#endif /* VRX_WORLD_VRX_LAP_H */
