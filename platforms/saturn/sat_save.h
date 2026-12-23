#ifndef VRX_SAT_SAVE_H
#define VRX_SAT_SAVE_H

/* The career's save in the console's internal backup RAM (career mode,
 * D-CRR-5): one file, VRXCAREER01, through the backup library of the BIOS,
 * so the console's own memory screen lists it beside other games' saves.
 * The backup RAM is never formatted from here. With a test runner
 * (sat_host.h, which writes that RAM directly) nothing is read or saved.
 * Neither call may run while the race physics uses the second CPU. */

#include <stdbool.h>

#include "career/vrx_career.h"
#include "core/vrx_options.h"

/* Read the saved career; false without a good one, *career unchanged. */
bool sat_save_load(vrx_career *career);

/* Write it, over the one before. False when it is not saved (no room, not
 * formatted, a runner): the game just goes on. */
bool sat_save_store(const vrx_career *career);

/* The settings (D-OPT-1), the same way in a file of their own, VRXOPTION01. */
bool sat_save_load_options(vrx_options *options);
bool sat_save_store_options(const vrx_options *options);

#endif /* VRX_SAT_SAVE_H */
