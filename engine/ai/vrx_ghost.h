#ifndef VRX_AI_VRX_GHOST_H
#define VRX_AI_VRX_GHOST_H

/* The ghost of a time trial (D-GHO-1..): the best lap as poses of the car,
 * several a second, and the tick it reached every segment of the track. It
 * is not a simulation: it touches nothing, and an old ghost stays right when
 * the physics change. Integer only, no heap, no I/O. The structs are large
 * and the caller's. */

#include <stdint.h>

#include "physics/vrx_physics.h"
#include "world/vrx_circuits.h"
#include "world/vrx_lap.h"
#include "world/vrx_track.h"

#define VRX_GHOST_EVERY       4    /* ticks between poses: 15 a second */
#define VRX_GHOST_MAX_SAMPLES 8192 /* over nine minutes */
#define VRX_GHOST_MAX_TICKS   ((VRX_GHOST_MAX_SAMPLES - 2) * VRX_GHOST_EVERY)

typedef struct vrx_ghost_sample {
    fx32 position[3];
    fx_turn rotation[3];
    int16_t steering;      /* turn units */
    uint8_t suspension[4]; /* 1/128 m */
} vrx_ghost_sample;

typedef struct vrx_ghost {
    uint32_t ticks;      /* lap time; 0 = no ghost */
    uint32_t track_hash; /* the road it was driven on */
    uint16_t segments;   /* of that track */
    uint16_t count;      /* samples; the last is at the line, at `ticks` */
    uint16_t reached[VRX_TRACK_MAX_SEGMENTS]; /* tick, by segments after the
                                               * line */
    vrx_ghost_sample sample[VRX_GHOST_MAX_SAMPLES];
} vrx_ghost;

/* A time trial: the best lap, and the one being driven. */
typedef struct vrx_ghost_run {
    vrx_ghost best;     /* load it before vrx_ghost_run_begin */
    vrx_ghost lap;
    int recording;      /* the running lap is complete so far */
    int progress;       /* segments after the line */
    int has_delta;
    int32_t delta;      /* ticks behind the ghost, at the last segment */
    int has_result;     /* a lap was completed ... */
    int32_t result;     /* ... so many ticks slower than the best before it */
    int improved;       /* ... and is the best now */
} vrx_ghost_run;

/* Before a race, with its circuit loaded: nothing driven yet. A best lap of
 * another road is dropped. */
void vrx_ghost_run_begin(vrx_ghost_run *run);

/* After every race tick, with the player's lap state, event of this tick and
 * body. Returns 1 when run->best is a new one: save it. */
int vrx_ghost_run_tick(vrx_ghost_run *run, const vrx_lap_state *lap,
                       vrx_lap_event event, const vrx_vehicle_state *body);

/* The ghost `tick` ticks into its lap: position, rotation, steering,
 * suspension and wheel speed of *body, the rest zero. 0 without a ghost or
 * when it has finished. */
int vrx_ghost_pose(const vrx_ghost *ghost, uint32_t tick,
                   vrx_vehicle_state *body);

/* The save: big endian, with a version, `key` (what it is the ghost of; the
 * caller's) and a checksum. Save returns the bytes used, at most
 * VRX_GHOST_SAVE_MAX; load returns 0 and leaves *ghost without a lap when
 * the bytes are not a good save for that key. */
#define VRX_GHOST_SAVE_MAX \
    (24 + 2 * VRX_TRACK_MAX_SEGMENTS + 24 * VRX_GHOST_MAX_SAMPLES)
uint32_t vrx_ghost_save(const vrx_ghost *ghost, uint32_t key, uint8_t *out);
int vrx_ghost_load(vrx_ghost *ghost, uint32_t key, const uint8_t *in,
                   uint32_t size);

/* The same for the Saturn's small backup RAM (D-SFT-3): five poses a second,
 * 30 bytes a second in all, without the steering. `serial` tells newer saves
 * from older ones. Pack returns 0 without a ghost or for a lap too long,
 * over 134 s. Unpack needs the ghost's circuit loaded, and works out when
 * the ghost reached each segment. */
#define VRX_GHOST_PACK_MAX 4096
uint32_t vrx_ghost_pack(const vrx_ghost *ghost, uint32_t key, uint32_t serial,
                        uint8_t out[VRX_GHOST_PACK_MAX]);
int vrx_ghost_unpack(vrx_ghost *ghost, uint32_t key, const uint8_t *in,
                     uint32_t size);
/* Is it a good save, and of what? */
int vrx_ghost_packed(const uint8_t *in, uint32_t size, uint32_t *key,
                     uint32_t *serial);

/* Where records and ghosts of a circuit are kept: the reversed circuits come
 * after the others. */
#define VRX_GHOST_COURSE(circuit, reversed) \
    ((circuit) + ((reversed) ? VRX_CIRCUIT_COUNT : 0))

#endif /* VRX_AI_VRX_GHOST_H */
