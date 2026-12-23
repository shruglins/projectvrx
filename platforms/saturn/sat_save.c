/* The saves in backup RAM (D-CRR-5, D-OPT-1, D-SFT-3). See sat_save.h. */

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
#define DATA_BYTES 4096 /* the largest file */
_Static_assert(VRX_CAREER_SAVE_BYTES <= DATA_BYTES &&
                   VRX_RECORDS_SAVE_BYTES <= DATA_BYTES &&
                   VRX_GHOST_PACK_MAX <= DATA_BYTES,
               "room for every save");
static uint32_t g_data[DATA_BYTES / 4]; /* aligned for the BIOS */

static const char g_name[] = "VRXCAREER01";
static const char g_comment[] = "VRX CAREER";
static const char g_options_name[] = "VRXOPTION01";
static const char g_options_comment[] = "VRX OPTION"; /* 10 at most */
static const char g_records_name[] = "VRXRECORD01";
static const char g_records_comment[] = "VRX TIMES";
static const char g_ghost_comment[] = "VRX GHOST";

/* A fixed date, 2026-12-22: the console's clock is not read. */
#define SAVE_DATE 24706080u

static bool g_with_host;

void sat_save_with_host(void)
{
    g_with_host = true;
}

/* Unpack the library once; is the backup RAM there and formatted? A full one
 * is good enough here: an older save can still be read or replaced. */
static bool ready(void)
{
    static bool unpacked;
    static bup_devices_t devices;
    bup_stat_t stat;
    bup_status_t status;

    if (sat_host_present() && !g_with_host) {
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

/* A whole file to g_data; its size, 0 without a good one. */
static uint32_t file_read_any(const char *name)
{
    bup_directory_t file;

    if (!ready()) {
        return 0;
    }
    /* Its size first: the read has no limit of its own. */
    memset(&file, 0, sizeof file);
    if (bup_dir(BUP_DEVICE_INTERNAL, name, 1, &file) != 1 ||
        file.data_size > sizeof g_data ||
        bup_read(BUP_DEVICE_INTERNAL, name, g_data) != BUP_OK) {
        return 0;
    }
    return file.data_size;
}

/* A whole file of `bytes` to or from g_data. */
static bool file_read(const char *name, uint32_t bytes)
{
    return file_read_any(name) == bytes;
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

bool sat_save_load_records(vrx_records *records)
{
    return file_read(g_records_name, VRX_RECORDS_SAVE_BYTES) &&
           vrx_records_load(records, (const uint8_t *)g_data,
                            VRX_RECORDS_SAVE_BYTES) != 0;
}

bool sat_save_store_records(const vrx_records *records)
{
    if (!ready()) {
        return false;
    }
    vrx_records_save(records, (uint8_t *)g_data);
    return file_write(g_records_name, g_records_comment,
                      VRX_RECORDS_SAVE_BYTES);
}

static const char *ghost_name(int slot)
{
    static char name[] = "VRXGHOST_01";

    name[10] = (char)('1' + slot);
    return name;
}

bool sat_save_load_ghost(vrx_ghost *ghost, uint32_t key)
{
    int i;

    ghost->ticks = 0;
    for (i = 0; i < SAT_SAVE_GHOSTS; i++) {
        uint32_t size = file_read_any(ghost_name(i));

        if (size != 0 &&
            vrx_ghost_unpack(ghost, key, (const uint8_t *)g_data, size)) {
            return true;
        }
    }
    return false;
}

bool sat_save_store_ghost(const vrx_ghost *ghost, uint32_t key)
{
    uint32_t oldest = UINT32_MAX, newest = 0, size;
    int slot = 0, i;

    if (!ready()) {
        return false;
    }

    /* Its own place, else an empty one, else that of the oldest. */
    for (i = 0; i < SAT_SAVE_GHOSTS; i++) {
        uint32_t found = 0, serial = 0;

        size = file_read_any(ghost_name(i));
        if (size != 0 && vrx_ghost_packed((const uint8_t *)g_data, size,
                                          &found, &serial)) {
            newest = serial > newest ? serial : newest;
            if (found == key) {
                slot = i;
                oldest = 0; /* nothing is older */
                continue;
            }
        }
        if (serial < oldest) {
            oldest = serial;
            slot = i;
        }
    }
    size = vrx_ghost_pack(ghost, key, newest + 1u, (uint8_t *)g_data);
    return size != 0 && file_write(ghost_name(slot), g_ghost_comment, size);
}
