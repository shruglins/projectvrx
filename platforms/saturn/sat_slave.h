#ifndef VRX_SAT_SLAVE_H
#define VRX_SAT_SLAVE_H

/* The second SH-2 (D-S5-33). It runs one job at a time, on its own 16 KB
 * stack, while the first CPU goes on.
 *
 * The two CPUs do not see each other's caches. Writes go through to memory
 * on both (write-through), so the only danger is a stale line:
 * - the second CPU clears its whole cache before every job, so it sees
 *   everything the first CPU wrote before sat_slave_start;
 * - after sat_slave_wait the first CPU must clear the lines of whatever the
 *   job wrote (cpu_cache_area_purge) before it reads them. */

#include <stdbool.h>
#include <stdint.h>

/* Between ordinary loads and stores and a flag the other CPU looks at: keeps
 * the compiler from moving them across. */
#define SAT_COMPILER_BARRIER() __asm__ volatile("" ::: "memory")

/* Once, at boot, before the pad (it switches the second CPU off and on
 * through the SMPC). */
void sat_slave_init(void);

/* Start `job` on the second CPU. Only when no job is running. */
void sat_slave_start(void (*job)(void));

/* Wait until the job has returned. */
void sat_slave_wait(void);

/* Bytes of the second CPU's stack used so far, the deepest point. Only
 * while no job is running. */
uint32_t sat_slave_stack_used(void);

#endif /* VRX_SAT_SLAVE_H */
