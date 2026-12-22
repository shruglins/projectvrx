/* Files from the disc, with a limit on every wait. See sat_cd.h. */

#include "sat_cd.h"

#include <yaul.h>

#include <string.h>

#include "sat_time.h"

#define CD_REG(x) (*(volatile uint16_t *)CD_BLOCK(x))
#define CD_DATA   CD_REG(0x00)
#define CD_HIRQ   CD_REG(0x08) /* writing 0 clears a bit, 1 leaves it */
#define CD_CR1    CD_REG(0x18)
#define CD_CR2    CD_REG(0x1C)
#define CD_CR3    CD_REG(0x20)
#define CD_CR4    CD_REG(0x24)

#define HIRQ_CMOK 0x0001u /* ready for a command */
#define HIRQ_DRDY 0x0002u /* data ready to be fetched */
#define HIRQ_ESEL 0x0040u /* selector work done */
#define HIRQ_EHST 0x0080u /* fetched sectors deleted */

#define STATUS_REJECT 0xFFu
#define STATUS_WAIT   0x80u

#define COUNTS_PER_MS (1000000u / sat_time_us(1000))
#define COMMAND_MS 200u
#define SECTOR_MS  3000u /* a stopped drive has to spin up and seek */

static uint16_t g_reply[4]; /* to the last command */
static uint32_t g_counts, g_budget;
static uint16_t g_last;

/* Timer counts since sat_cd_begin. Every loop here calls it, far more often
 * than the timer wraps. */
static uint32_t clock_now(void)
{
    uint16_t now = sat_time_now();

    g_counts += (uint16_t)(now - g_last);
    g_last = now;
    return g_counts;
}

static bool expired(uint32_t start, uint32_t ms)
{
    uint32_t now = clock_now();

    return now - start > ms * COUNTS_PER_MS || now > g_budget;
}

void sat_cd_begin(uint32_t budget_ms)
{
    g_counts = 0;
    g_last = sat_time_now();
    g_budget = budget_ms * COUNTS_PER_MS;
}

uint32_t sat_cd_ms(void)
{
    return clock_now() / COUNTS_PER_MS;
}

static bool wait_flag(uint16_t flag, uint32_t ms)
{
    uint32_t start = clock_now();

    while ((CD_HIRQ & flag) == 0) {
        if (expired(start, ms)) {
            return false;
        }
    }
    return true;
}

/* One command; `clear` are the flags its work will set. The answer's fourth
 * word goes to `answer` if that is not NULL. */
static bool command(uint16_t clear, uint16_t cr1, uint16_t cr2, uint16_t cr3,
                    uint16_t cr4, uint16_t *answer)
{
    uint32_t start = clock_now();
    unsigned status;

    do {
        if (!wait_flag(HIRQ_CMOK, COMMAND_MS)) {
            return false;
        }
        CD_HIRQ = (uint16_t)~(HIRQ_CMOK | clear);
        CD_CR1 = cr1;
        CD_CR2 = cr2;
        CD_CR3 = cr3;
        CD_CR4 = cr4;
        if (!wait_flag(HIRQ_CMOK, COMMAND_MS)) {
            return false;
        }
        g_reply[0] = CD_CR1;
        g_reply[1] = CD_CR2;
        g_reply[2] = CD_CR3;
        g_reply[3] = CD_CR4;
        status = g_reply[0] >> 8;
        if (answer != NULL) {
            *answer = g_reply[3];
        }
        if (status == STATUS_REJECT) {
            return false;
        }
    } while ((status & STATUS_WAIT) != 0 && !expired(start, COMMAND_MS));
    return (status & STATUS_WAIT) == 0;
}

static bool selector(uint16_t cr1, uint16_t cr2, uint16_t cr3)
{
    return command(HIRQ_ESEL, cr1, cr2, cr3, 0, NULL) &&
           wait_flag(HIRQ_ESEL, COMMAND_MS);
}

bool sat_cd_init(void)
{
    (void)command(0, 0x7500, 0, 0, 0, NULL); /* abort file work */
    return command(0, 0x0400, 0x0002, 0, 0x0001, NULL) && /* initialise */
           command(0, 0x0600, 0, 0, 0, NULL) && /* end any transfer */
           selector(0x48FC, 0, 0) &&            /* all filters to default */
           selector(0x6000, 0, 0) &&            /* 2048-byte sectors */
           selector(0x3000, 0, 0);              /* drive to filter 0 */
}

bool sat_cd_start(uint32_t lba, uint32_t count)
{
    uint32_t fad = LBA2FAD(lba);

    return selector(0x4800, 0, 0) && /* empty buffer 0 */
           command(0, (uint16_t)(0x1080 | fad >> 16), (uint16_t)fad,
                   (uint16_t)(0x0080 | count >> 16), (uint16_t)count, NULL);
}

bool sat_cd_next(uint16_t sector[SAT_CD_SECTOR_WORDS])
{
    uint32_t start = clock_now();
    uint16_t ready = 0;
    uint32_t i;

    for (;;) {
        if (command(0, 0x5100, 0, 0, 0, &ready) && ready != 0) {
            break;
        }
        if (expired(start, SECTOR_MS)) {
            return false;
        }
    }
    /* Fetch and delete the oldest sector of buffer 0. */
    if (!command(HIRQ_DRDY | HIRQ_EHST, 0x6300, 0, 0, 1, NULL) ||
        !wait_flag(HIRQ_DRDY, COMMAND_MS)) {
        return false;
    }
    for (i = 0; i < SAT_CD_SECTOR_WORDS; i++) {
        sector[i] = CD_DATA;
    }
    return command(0, 0x0600, 0, 0, 0, NULL) &&
           wait_flag(HIRQ_EHST, COMMAND_MS);
}

bool sat_cd_play_track(int track)
{
    /* From index 1 to the track's last index; 0x0F: repeat for ever. */
    return command(0, 0x1000, (uint16_t)(track << 8 | 1), 0x0F00,
                   (uint16_t)(track << 8 | 99), NULL);
}

bool sat_cd_pause(void)
{
    return command(0, 0x11FF, 0xFFFF, 0, 0, NULL); /* seek to nowhere */
}

int sat_cd_playing(void)
{
    /* Get status: 3 = playing; the track in the second word. */
    if (!command(0, 0, 0, 0, 0, NULL) || (g_reply[0] >> 8 & 0x0F) != 3) {
        return 0;
    }
    return g_reply[1] & 0xFF;
}

/* Big-endian half of a both-endian ISO 9660 number; any alignment. */
static uint32_t be32(const uint8_t *p)
{
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 |
           p[3];
}

bool sat_cd_find(const char *name, uint16_t sector[SAT_CD_SECTOR_WORDS],
                 uint32_t *lba, uint32_t *bytes)
{
    const uint8_t *data = (const uint8_t *)sector;
    uint32_t length = strlen(name);
    uint32_t dir, sectors, at;

    /* The volume descriptor holds the root directory's record. */
    if (!sat_cd_start(16, 1) || !sat_cd_next(sector) ||
        memcmp(data, "\1CD001", 6) != 0) {
        return false;
    }
    dir = be32(data + 156 + 6);
    sectors = be32(data + 156 + 14) / SAT_CD_SECTOR_BYTES;
    if (sectors == 0 || sectors > 16 || !sat_cd_start(dir, sectors)) {
        return false;
    }
    while (sectors-- > 0) {
        if (!sat_cd_next(sector)) {
            return false;
        }
        /* Records do not cross sectors; a length of 0 ends the sector. */
        for (at = 0; at + 33 < SAT_CD_SECTOR_BYTES && data[at] > 33;
             at += data[at]) {
            const uint8_t *entry = data + at;

            /* The name on the disc ends in ";1". */
            if (at + 33 + length + 1 <= SAT_CD_SECTOR_BYTES &&
                entry[32] == length + 2 &&
                memcmp(entry + 33, name, length) == 0 &&
                entry[33 + length] == ';') {
                *lba = be32(entry + 6);
                *bytes = be32(entry + 14);
                return true;
            }
        }
    }
    return false;
}
