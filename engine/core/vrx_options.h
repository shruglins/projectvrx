#ifndef VRX_CORE_VRX_OPTIONS_H
#define VRX_CORE_VRX_OPTIONS_H

/* The player's settings (options menu, D-OPT-1), and their save: a file of
 * its own beside the career's, so a new career does not touch them. */

#include <stdint.h>

typedef struct vrx_options {
    uint8_t high_res; /* Saturn: races in 704x480 instead of 352x240 */
    uint8_t manual;   /* the player shifts the gears (D-TRN-1) */
} vrx_options;

void vrx_options_init(vrx_options *options); /* everything off */

/* A fixed number of bytes with a version and a checksum. A version 1 save,
 * from before the transmission, loads with the automatic one. Load returns 0 and
 * leaves *options alone when the bytes are not a good save. */
#define VRX_OPTIONS_SAVE_BYTES 16
void vrx_options_save(const vrx_options *options,
                      uint8_t out[VRX_OPTIONS_SAVE_BYTES]);
int vrx_options_load(vrx_options *options,
                     const uint8_t in[VRX_OPTIONS_SAVE_BYTES]);

#endif /* VRX_CORE_VRX_OPTIONS_H */
