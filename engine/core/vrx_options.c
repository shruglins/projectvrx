/* The player's settings (D-OPT-1). See vrx_options.h. */

#include "core/vrx_options.h"

#include <string.h>

/* "VRXO", version, settings, zeros, checksum in the last byte. */
enum { AT_VERSION = 4, AT_HIGH_RES, AT_MANUAL,
       AT_CHECK = VRX_OPTIONS_SAVE_BYTES - 1 };
#define SAVE_VERSION 2 /* 1 had no transmission: that byte is 0 */

static const uint8_t g_magic[4] = { 'V', 'R', 'X', 'O' };

static uint8_t checksum(const uint8_t *bytes)
{
    unsigned sum = 0x5Au;
    int i;

    for (i = 0; i < AT_CHECK; i++) {
        sum = (sum * 31u + bytes[i]) & 0xFFu;
    }
    return (uint8_t)sum;
}

void vrx_options_init(vrx_options *options)
{
    memset(options, 0, sizeof *options);
}

void vrx_options_save(const vrx_options *options,
                      uint8_t out[VRX_OPTIONS_SAVE_BYTES])
{
    memset(out, 0, VRX_OPTIONS_SAVE_BYTES);
    memcpy(out, g_magic, sizeof g_magic);
    out[AT_VERSION] = SAVE_VERSION;
    out[AT_HIGH_RES] = options->high_res != 0;
    out[AT_MANUAL] = options->manual != 0;
    out[AT_CHECK] = checksum(out);
}

int vrx_options_load(vrx_options *options,
                     const uint8_t in[VRX_OPTIONS_SAVE_BYTES])
{
    if (memcmp(in, g_magic, sizeof g_magic) != 0 ||
        in[AT_VERSION] < 1 ||
        in[AT_VERSION] > SAVE_VERSION || in[AT_CHECK] != checksum(in)) {
        return 0;
    }
    options->high_res = in[AT_HIGH_RES] != 0;
    options->manual = in[AT_VERSION] >= 2 && in[AT_MANUAL] != 0;
    return 1;
}
