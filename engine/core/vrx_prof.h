#ifndef VRX_CORE_VRX_PROF_H
#define VRX_CORE_VRX_PROF_H

/* Where the time of a picture goes, inside the engine (D-S5-27). A platform
 * that wants to know names a header in VRX_PROF_HEADER that defines
 *   vrx_prof_enter(part)  time from here on belongs to `part`; returns the
 *                         part it belonged to
 *   vrx_prof_leave(old)   back to that part
 * Every moment belongs to one part only, so the parts add up. Without the
 * header (PC, and the normal disc) both are nothing. Never changes results. */

typedef enum vrx_prof_part {
    VRX_PROF_NONE = 0,
    VRX_PROF_PLAYER,   /* the player's step, without search and barrier */
    VRX_PROF_SNAPSHOT, /* where every car is (vrx_car_track_get) */
    VRX_PROF_DRIVE,    /* opponents: steering, speed, motion */
    VRX_PROF_TRAFFIC,  /* opponents: other cars, line choice */
    VRX_PROF_BARRIER,  /* barrier solve, every car */
    VRX_PROF_CONTACT,  /* car to car */
    VRX_PROF_LAPS,     /* lap clocks, race clock, places */
    VRX_PROF_SEARCH,   /* nearest track segment, whoever asks */
    VRX_PROF_POSTS,    /* drawing: barrier posts and panels, sorting */
    VRX_PROF_CARS,     /* drawing: cars */
    VRX_PROF_SCENERY,  /* drawing: trees, gantry, sorted quads */
    VRX_PROF_COUNT
} vrx_prof_part;

#ifdef VRX_PROF_HEADER
#include VRX_PROF_HEADER
#else
static inline int vrx_prof_enter(vrx_prof_part part)
{
    (void)part;
    return 0;
}

static inline void vrx_prof_leave(int old)
{
    (void)old;
}
#endif

#endif /* VRX_CORE_VRX_PROF_H */
