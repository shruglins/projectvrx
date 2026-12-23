#ifndef VRX_PC_OPTIONS_H
#define VRX_PC_OPTIONS_H

/* The settings on the PC (D-TRN-1): %APPDATA%\ProjectVRX\options.sav, the
 * same file for every build of the game. */

#include "core/vrx_options.h"

/* The saved options; 0 and *options untouched when there is no good save. */
int pc_options_load(vrx_options *options);

/* 1 when written. The old save stays until the new one is complete. */
int pc_options_store(const vrx_options *options);

#endif /* VRX_PC_OPTIONS_H */
