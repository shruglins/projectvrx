/* Career and settings in backup RAM (D-CRR-5, D-OPT-1). See sat_save.h. */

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
static const char g_options_name[] = "VRXOPTION01";
static const char g_options_comment[] = "VRX OPTION"; /* 10 at most */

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

/* A whole file of `bytes` to or from g_data. */
static bool file_read(const char *name, uint32_t bytes)
{
    bup_directory_t file;

    if (!ready()) {
        return false;
    }
    /* Its size first: the read has no limit of its own. */
    memset(&file, 0, sizeof file);
    if (bup_dir(BUP_DEVICE_INTERNAL, name, 1, &file) != 1 ||
        file.data_size != bytes) {
        return false;
    }
    return bup_read(BUP_DEVICE_INTERNAL, name, g_data) == BUP_OK;
}

static bool file_write(const char *name, const char *comment, uint32_t bytes)
{
    bup_directory_t file;

    memset(&file, 0, sizeof file);
    memcpy(file.filename, name, strlen(name) + 1);
    memcpy(file.comment, comment, strlen(comment) + 1);
    file.language = BUP_LANG_ENGLISH;
    file.date = SAVE_DATE;
    file.data_size = bytes;
    if (bup_write(BUP_DEVICE_INTERNAL, &file, g_data,
                  BUP_WRITE_MODE_OVERWRITE) != BUP_OK) {
        return false;
    }
    return bup_verify(BUP_DEVICE_INTERNAL, name, g_data) == BUP_OK;
}

bool sat_save_load(vrx_career *career)
{
    return file_read(g_name, VRX_CAREER_SAVE_BYTES) &&
           vrx_career_load(career, (const uint8_t *)g_data) != 0;
}

bool sat_save_store(const vrx_career *career)
{
    if (!ready()) {
        return false;
    }
    vrx_career_save(career, (uint8_t *)g_data);
    return file_write(g_name, g_comment, VRX_CAREER_SAVE_BYTES);
}

bool sat_save_load_options(vrx_options *options)
{
    return file_read(g_options_name, VRX_OPTIONS_SAVE_BYTES) &&
           vrx_options_load(options, (const uint8_t *)g_data) != 0;
}

bool sat_save_store_options(const vrx_options *options)
{
    if (!ready()) {
        return false;
    }
    vrx_options_save(options, (uint8_t *)g_data);
    return file_write(g_options_name, g_options_comment,
                      VRX_OPTIONS_SAVE_BYTES);
}
