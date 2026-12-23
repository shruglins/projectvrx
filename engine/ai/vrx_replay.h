#ifndef VRX_AI_VRX_REPLAY_H
#define VRX_AI_VRX_REPLAY_H

/* Replay of a race (D-CRR-13). The simulation gives the same result for the
 * same start and the same input on every tick, so a replay is the race as it
 * stood on the grid - cars, upgrades, damage, everything is in vrx_race -
 * and the player's pedals and steering, run-length packed. Playing it steps
 * the race again. No heap, no I/O. */

#include <stdint.h>

#include "ai/vrx_race.h"

/* The input of both platforms: pedals up or down, steering left, middle or
 * right at this lock (turn units). Anything else cannot be recorded. */
#define VRX_REPLAY_STEER ((fx32)2048)

/* Runs of equal input. Ten changes a second fill it after 13 minutes; a race
 * takes about three. */
#define VRX_REPLAY_RUNS 8192

typedef struct vrx_replay {
    vrx_race start;     /* on the grid */
    uint8_t circuit;    /* vrx_circuit_id */
    uint8_t weather;    /* vrx_weather of the race */
    uint8_t reversed;   /* the circuit the other way round (D-REV-1) */
    uint8_t recording;  /* 0 = nothing more goes in */
    uint16_t runs;      /* used */
    uint32_t ticks;     /* recorded */
    /* playing */
    uint16_t run, left; /* the next run, ticks left of the one before it */
    uint16_t packed;    /* the run being played */
    int16_t shift;      /* of the tick vrx_replay_next returned last */
    uint16_t data[VRX_REPLAY_RUNS]; /* input << 12 | ticks; or a
                                     * gear change (D-TRN-3) */
} vrx_replay;

/* Record from here: `race` as it starts, everything about it set. */
void vrx_replay_begin(vrx_replay *r, const vrx_race *race, int circuit);

/* The input of the next tick, before vrx_race_step gets it. When it does not
 * fit any more the recording ends there, and so will the replay. */
void vrx_replay_record(vrx_replay *r, const vrx_sim_input *input);

/* The player shifts up (+1) or down (-1) in the next tick (vrx_race_shift
 * returned 1): before that tick's vrx_replay_record. */
void vrx_replay_record_shift(vrx_replay *r, int step);

/* Put the start back into *race. The circuit has to be loaded, in the
 * weather of the recording. */
void vrx_replay_rewind(vrx_replay *r, vrx_race *race);

/* The input of the next tick; 0 at the end of the recording. Then
 * vrx_replay_shift is what to give vrx_race_shift before the step: +1, -1, or
 * 0 for no gear change. */
int vrx_replay_next(vrx_replay *r, vrx_sim_input *input);
int vrx_replay_shift(const vrx_replay *r);

#endif /* VRX_AI_VRX_REPLAY_H */
