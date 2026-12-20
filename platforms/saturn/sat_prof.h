#ifndef VRX_SAT_PROF_H
#define VRX_SAT_PROF_H

/* Engine timers (engine/core/vrx_prof.h) on the free-running timer. Only in
 * a disc built with "tools/saturn_build.sh profile": each switch costs a
 * few microseconds. */

#include <stdint.h>

#include "sat_time.h"

extern uint32_t sat_prof_counts[VRX_PROF_COUNT]; /* picture in progress */
extern int sat_prof_part;
extern uint16_t sat_prof_start;

static inline int vrx_prof_enter(vrx_prof_part part)
{
    uint16_t now = sat_time_now();
    int old = sat_prof_part;

    sat_prof_counts[old] += (uint16_t)(now - sat_prof_start);
    sat_prof_start = now;
    sat_prof_part = part;
    return old;
}

static inline void vrx_prof_leave(int old)
{
    (void)vrx_prof_enter((vrx_prof_part)old);
}

#endif /* VRX_SAT_PROF_H */
