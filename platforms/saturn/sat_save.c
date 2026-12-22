/* Career save in backup RAM (D-CRR-5). See sat_save.h. */

#include "sat_save.h"

#include <yaul.h>

#include <string.h>

#include "sat_host.h"

/* The BIOS backup library, by the documented vectors (ST-162, "Backup
 * library"). The BIOS leaves two pointers in low memory: the routine that
 * unpacks the library into RAM, and, once it has run, the table of its
 * functions. If YAUL has an interface of its own to it, that can take the
 * place of this block. */
#define BUP_INIT_POINTER  (*(volatile uint32_t *)0x06000358)
#define BUP_TABLE_POINTER (*(volatile uint32_t *)0x06000354)
#define BUP_FUNCTION(offset) \
    (*(volatile uint32_t *)(BUP_TABLE_POINTER + (offset)))

enum { BUP_STAT = 12, BUP_WRITE = 16, BUP_READ = 20, BUP_DIR = 28,
       BUP_VERIFY = 32 }; /* offsets in the table */

#define BUP_INTERNAL  0u /* device: the console's own backup RAM */
#define BUP_OVERWRITE 0u /* BUP_Write: replace a file of the same name */
#define BUP_ENGLISH   1u

typedef struct bup_config {
    uint16_t unit, partitions;
} bup_config;

typedef struct bup_stat {
    uint32_t total_size, total_blocks, block_size;
    uint32_t free_size, free_blocks, files;
} bup_stat;

typedef struct bup_dir {
    uint8_t name[12];    /* 11 characters and a 0 */
    uint8_t comment[11]; /* 10 and a 0 */
    uint8_t language;
    uint32_t date;       /* minutes since 1980-01-01 */
    uint32_t size;       /* bytes */
    uint16_t blocks;     /* the library fills it in */
} bup_dir;

typedef void (*bup_init_fn)(uint32_t *library, uint32_t *work,
                            bup_config *config);
typedef int32_t (*bup_stat_fn)(uint32_t device, uint32_t size, bup_stat *out);
typedef int32_t (*bup_write_fn)(uint32_t device, bup_dir *file,
                                const uint8_t *data, uint8_t keep);
typedef int32_t (*bup_read_fn)(uint32_t device, const uint8_t *name,
                               uint8_t *data);
typedef int32_t (*bup_dir_fn)(uint32_t device, const uint8_t *name,
                              uint16_t count, bup_dir *out);
typedef int32_t (*bup_verify_fn)(uint32_t device, const uint8_t *name,
                                 const uint8_t *data);

/* Sizes the library asks for: 16 KB for itself, 8 KB to work in. */
static uint32_t g_library[16384 / 4] __aligned(16);
static uint32_t g_work[8192 / 4] __aligned(16);
static uint32_t g_data[VRX_CAREER_SAVE_BYTES / 4]; /* aligned for the BIOS */

static const char g_name[] = "VRXCAREER01";
static const char g_comment[] = "VRX CAREER";

/* A fixed date, 2026-12-22: the console's clock is not read. */
#define SAVE_DATE 24706080u

/* Unpack the library once; is the backup RAM there and formatted? */
static bool ready(void)
{
    static bool unpacked;
    static bup_config config[3];
    bup_stat stat;

    if (sat_host_present()) {
        return false;
    }
    if (!unpacked) {
        ((bup_init_fn)BUP_INIT_POINTER)(g_library, g_work, config);
        cpu_cache_purge(); /* new code in RAM */
        unpacked = true;
    }
    return ((bup_stat_fn)BUP_FUNCTION(BUP_STAT))(
               BUP_INTERNAL, VRX_CAREER_SAVE_BYTES, &stat) == 0;
}

bool sat_save_load(vrx_career *career)
{
    bup_dir file;

    if (!ready()) {
        return false;
    }
    /* Its size first: the read has no limit of its own. */
    memset(&file, 0, sizeof file);
    if (((bup_dir_fn)BUP_FUNCTION(BUP_DIR))(
            BUP_INTERNAL, (const uint8_t *)g_name, 1, &file) != 1 ||
        file.size != VRX_CAREER_SAVE_BYTES) {
        return false;
    }
    if (((bup_read_fn)BUP_FUNCTION(BUP_READ))(
            BUP_INTERNAL, (const uint8_t *)g_name, (uint8_t *)g_data) != 0) {
        return false;
    }
    return vrx_career_load(career, (const uint8_t *)g_data) != 0;
}

bool sat_save_store(const vrx_career *career)
{
    bup_dir file;

    if (!ready()) {
        return false;
    }
    vrx_career_save(career, (uint8_t *)g_data);
    memset(&file, 0, sizeof file);
    memcpy(file.name, g_name, sizeof g_name);
    memcpy(file.comment, g_comment, sizeof g_comment);
    file.language = BUP_ENGLISH;
    file.date = SAVE_DATE;
    file.size = VRX_CAREER_SAVE_BYTES;
    if (((bup_write_fn)BUP_FUNCTION(BUP_WRITE))(
            BUP_INTERNAL, &file, (const uint8_t *)g_data,
            BUP_OVERWRITE) != 0) {
        return false;
    }
    return ((bup_verify_fn)BUP_FUNCTION(BUP_VERIFY))(
               BUP_INTERNAL, (const uint8_t *)g_name,
               (const uint8_t *)g_data) == 0;
}
