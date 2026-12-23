#ifndef VRX_SAT_SAVE_H
#define VRX_SAT_SAVE_H

/* The career's save in the console's internal backup RAM (career mode,
 * D-CRR-5): one file, VRXCAREER01, through the backup library of the BIOS,
 * so the console's own memory screen lists it beside other games' saves.
 * The backup RAM is never formatted from here. With a test runner
 * (sat_host.h, which writes that RAM directly) nothing is read or saved.
 * Neither call may run while the race physics uses the second CPU. */

#include <stdbool.h>

#include "ai/vrx_ghost.h"
#include "career/vrx_career.h"
#include "career/vrx_records.h"
#include "core/vrx_options.h"

/* Read the saved career; false without a good one, *career unchanged. */
bool sat_save_load(vrx_career *career);

/* Write it, over the one before. False when it is not saved (no room, not
 * formatted, a runner): the game just goes on. */
bool sat_save_store(const vrx_career *career);

/* The settings (D-OPT-1), the same way in a file of their own, VRXOPTION01. */
bool sat_save_load_options(vrx_options *options);
bool sat_save_store_options(const vrx_options *options);

/* Save under the test runner too, which otherwise nothing does: its reports
 * are in the last quarter of the same RAM, so only a few small files. */
void sat_save_with_host(void);

/* The best times (D-REC-1), VRXRECORD01. */
bool sat_save_load_records(vrx_records *records);
bool sat_save_store_records(const vrx_records *records);

/* Ghosts of the time trial (D-SFT-3), VRXGHOST_01 to _03: the last three
 * different keys (circuit, direction, car and weather) saved. Loading needs
 * the ghost's circuit loaded. Storing one of a new key replaces the oldest;
 * false also for a lap too long to save. */
#define SAT_SAVE_GHOSTS 3
bool sat_save_load_ghost(vrx_ghost *ghost, uint32_t key);
bool sat_save_store_ghost(const vrx_ghost *ghost, uint32_t key);

#endif /* VRX_SAT_SAVE_H */
