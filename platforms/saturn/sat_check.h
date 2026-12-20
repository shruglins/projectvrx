#ifndef VRX_SAT_CHECK_H
#define VRX_SAT_CHECK_H

#include <stdbool.h>

/* Determinism check screen (S4-1): runs the shared script, shows the state
 * hashes next to the expected ones and the step times. Needs dbgio and
 * sat_time; initialises the track. Returns true when all hashes match. */
bool sat_check_run(void);

#endif /* VRX_SAT_CHECK_H */
