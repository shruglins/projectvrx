/* The program's part in low work RAM. See sat_low.h. */

#include "sat_low.h"

#include <yaul.h>

#include "sat_cd.h"
#include "sat_lwram.h"

#define LOAD_TRIES 5
#define LOAD_MS    20000u

/* From the linker (sat_low.x). */
extern uint8_t sat_low_start[], sat_low_end[];

static sat_low_info g_info;

static bool load(void)
{
    static VRX_SLOW_RAM uint16_t sector[SAT_CD_SECTOR_WORDS];
    uint32_t want = (uint32_t)(sat_low_end - sat_low_start);
    /* Past the cache: it is read back, and run by both CPUs. */
    volatile uint16_t *to = (volatile uint16_t *)(0x20000000u |
                                                  (uint32_t)sat_low_start);
    uint32_t lba, bytes, words, i;

    g_info.bytes = 0;
    if (!sat_cd_init() || !sat_cd_find("LOW.BIN", sector, &lba, &bytes) ||
        bytes != want ||
        !sat_cd_start(lba, (bytes + SAT_CD_SECTOR_BYTES - 1) /
                               SAT_CD_SECTOR_BYTES)) {
        return false;
    }
    while (g_info.bytes < bytes) {
        if (!sat_cd_next(sector)) {
            return false;
        }
        words = (bytes - g_info.bytes) / 2;
        words = words > SAT_CD_SECTOR_WORDS ? SAT_CD_SECTOR_WORDS : words;
        for (i = 0; i < words; i++) {
            to[i] = sector[i];
        }
        for (i = 0; i < words; i++) {
            if (to[i] != sector[i]) {
                return false;
            }
        }
        to += words;
        g_info.bytes += words * 2;
    }
    return true;
}

bool sat_low_load(void)
{
    bool loaded = false;

    sat_cd_begin(LOAD_MS);
    for (g_info.tries = 0; g_info.tries < LOAD_TRIES && !loaded;
         g_info.tries++) {
        loaded = load();
    }
    g_info.ms = sat_cd_ms();
    cpu_cache_purge();
    return loaded;
}

const sat_low_info *sat_low_loaded(void)
{
    return &g_info;
}
