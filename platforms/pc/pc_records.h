#ifndef VRX_PC_RECORDS_H
#define VRX_PC_RECORDS_H

/* The saved records on the PC (D-REC-1): %APPDATA%\\ProjectVRX\\records.sav,
 * the same file for every build of the game. */

#include "career/vrx_records.h"

/* 0 and *records untouched when there is no good save. */
int pc_records_load(vrx_records *records);

/* 1 when written. The old save stays until the new one is complete. */
int pc_records_store(const vrx_records *records);

#endif /* VRX_PC_RECORDS_H */
