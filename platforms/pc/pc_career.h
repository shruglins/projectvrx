#ifndef VRX_PC_CAREER_H
#define VRX_PC_CAREER_H

/* The saved career on the PC (D-CRR-5): %APPDATA%\\ProjectVRX\\career.sav,
 * the same file for every build of the game. */

#include "career/vrx_career.h"

/* The saved career; 0 and *career untouched when there is no good save. */
int pc_career_load(vrx_career *career);

/* 1 when written. The old save stays until the new one is complete. */
int pc_career_store(const vrx_career *career);

#endif /* VRX_PC_CAREER_H */
