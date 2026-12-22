#ifndef VRX_SAT_CD_H
#define VRX_SAT_CD_H

/* Reading files from the disc (D-SND-9). YAUL's own calls (cdfs_*,
 * cd_block_sector_read, cd_block_cmd_selector_reset) wait for the drive
 * without a limit or stop on an assert; here every wait ends, so a bad disc
 * cannot hang the game. Needs sat_time_init. No interrupts, no allocation. */

#include <stdbool.h>
#include <stdint.h>

#define SAT_CD_SECTOR_BYTES 2048u
#define SAT_CD_SECTOR_WORDS (SAT_CD_SECTOR_BYTES / 2)

/* Start the time budget of everything until the next sat_cd_begin. */
void sat_cd_begin(uint32_t budget_ms);

/* Milliseconds since sat_cd_begin (as of the last call here). */
uint32_t sat_cd_ms(void);

/* The drive ready for reads. Also after a failed read, before a new try. */
bool sat_cd_init(void);

/* A file of the root directory, as "NAME.EXT". `sector` is work space. */
bool sat_cd_find(const char *name, uint16_t sector[SAT_CD_SECTOR_WORDS],
                 uint32_t *lba, uint32_t *bytes);

/* Read `count` sectors from `lba` on: start, then one call per sector. The
 * drive reads ahead into its own memory meanwhile. */
bool sat_cd_start(uint32_t lba, uint32_t count);
bool sat_cd_next(uint16_t sector[SAT_CD_SECTOR_WORDS]);

/* An audio track, over and over, and stop it (D-CRR-12). Both only ask the
 * drive and return; reading files stops the music too. After sat_cd_begin. */
bool sat_cd_play_track(int track);
bool sat_cd_pause(void);

/* The audio track the drive is playing now, 0 = none. */
int sat_cd_playing(void);

#endif /* VRX_SAT_CD_H */
