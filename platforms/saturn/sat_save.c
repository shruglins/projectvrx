/* Career save in backup RAM (D-CRR-5). See sat_save.h. */

#include "sat_save.h"

#include <yaul.h>

#include <stddef.h>
#include <string.h>

#include "sat_host.h"

/* The BIOS backup library, through YAUL's bup.h. YAUL turns the reset button
 * off around each call with an SMPC command, so no pad request (INTBACK) may
 * be issued meanwhile: see career_store in sat_game.c. */

/* What the BIOS library expects in memory. */
_Static_assert(sizeof(bup_directory_t) == 36 &&
                   offsetof(bup_directory_t, date) == 24 &&
                   offsetof(bup_directory_t, block_size) == 32,
               "backup directory layout");

static bup_t g_bup; /* 16 KB for the library, 8 KB for it to work in */
static uint32_t g_data[VRX_CAREER_SAVE_BYTES / 4]; /* aligned for the BIOS */

static const char g_name[] = "VRXCAREER01";
static const char g_comment[] = "VRX CAREER";

/* A fixed date, 2026-12-22: the console's clock is not read. */
#define SAVE_DATE 24706080u

/* Unpack the library once; is the backup RAM there and formatted? A full one
 * is good enough here: an older save can still be read or replaced. */
static bool ready(void)
{
    static bool unpacked;
    static bup_devices_t devices;
    bup_stat_t stat;
    bup_status_t status;

    if (sat_host_present()) {
        return false;
    }
    if (!unpacked) {
        bup_init(&g_bup, &devices);
        cpu_cache_purge(); /* new code in RAM */
        unpacked = true;
    }
    status = bup_status(BUP_DEVICE_INTERNAL, VRX_CAREER_SAVE_BYTES, &stat);
    return status == BUP_OK || status == BUP_NOT_ENOUGH_MEMORY;
}

bool sat_save_load(vrx_career *career)
{
    bup_directory_t file;

    if (!ready()) {
        return false;
    }
    /* Its size first: the read has no limit of its own. */
    memset(&file, 0, sizeof file);
    if (bup_dir(BUP_DEVICE_INTERNAL, g_name, 1, &file) != 1 ||
        file.data_size != VRX_CAREER_SAVE_BYTES) {
        return false;
    }
    if (bup_read(BUP_DEVICE_INTERNAL, g_name, g_data) != BUP_OK) {
        return false;
    }
    return vrx_career_load(career, (const uint8_t *)g_data) != 0;
}

bool sat_save_store(const vrx_career *career)
{
    bup_directory_t file;

    if (!ready()) {
        return false;
    }
    vrx_career_save(career, (uint8_t *)g_data);
    memset(&file, 0, sizeof file);
    memcpy(file.filename, g_name, sizeof g_name);
    memcpy(file.comment, g_comment, sizeof g_comment);
    file.language = BUP_LANG_ENGLISH;
    file.date = SAVE_DATE;
    file.data_size = VRX_CAREER_SAVE_BYTES;
    if (bup_write(BUP_DEVICE_INTERNAL, &file, g_data,
                  BUP_WRITE_MODE_OVERWRITE) != BUP_OK) {
        return false;
    }
    return bup_verify(BUP_DEVICE_INTERNAL, g_name, g_data) == BUP_OK;
}
