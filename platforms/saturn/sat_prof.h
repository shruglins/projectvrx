#ifndef VRX_SAT_PROF_H
#define VRX_SAT_PROF_H

/* Engine timers (engine/core/vrx_prof.h) on the free-running timer. Only in
 * a disc built with "tools/saturn_build.sh profile": each switch costs a
 * few microseconds. One set per CPU (D-S5-33): the physics runs on the
 * second one while the first draws. */

#include <stdint.h>

#include "sat_time.h"

extern uint32_t sat_prof_counts[2][VRX_PROF_COUNT]; /* picture in progress */
extern int sat_prof_part[2];
extern uint16_t sat_prof_start[2];

/* 0 = first (master) CPU, 1 = second (slave). */
static inline int sat_prof_cpu(void)
{
    return cpu_dual_executor_get() == CPU_SLAVE;
}

static inline int vrx_prof_enter(vrx_prof_part part)
{
    int cpu = sat_prof_cpu();
    uint16_t now = sat_time_now();
    int old = sat_prof_part[cpu];

    sat_prof_counts[cpu][old] += (uint16_t)(now - sat_prof_start[cpu]);
    sat_prof_start[cpu] = now;
    sat_prof_part[cpu] = part;
    return old;
}

static inline void vrx_prof_leave(int old)
{
    (void)vrx_prof_enter((vrx_prof_part)old);
}

#endif /* VRX_SAT_PROF_H */
