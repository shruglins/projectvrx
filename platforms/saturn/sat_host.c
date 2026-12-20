/* Link to the test runner on the PC. See sat_host.h. */

#include "sat_host.h"

#include <stdarg.h>
#include <stdio.h>

/* Internal backup RAM: 32 KB, one byte at every odd address, uncached. */
#define BACKUP_RAM ((volatile uint8_t *)0x20180001)

/* Record layout (byte offsets), shared with tools/saturn_run.ps1. */
#define REC_MAGIC   0x6000 /* "VRXHOST1", written by the runner */
#define REC_COMMAND 0x6008 /* SAT_HOST_COMMAND_LEN bytes, by the runner */
#define REC_STATUS  0x6010 /* 1 = running, 2 = done */
#define REC_LENGTH  0x6011 /* text length, big endian, 2 bytes */
#define REC_TEXT    0x6013
#define REC_END     0x8000

static const char g_magic[8] = { 'V', 'R', 'X', 'H', 'O', 'S', 'T', '1' };
static bool g_present;
static uint32_t g_length;

static void put(uint32_t offset, uint8_t value)
{
    BACKUP_RAM[offset * 2] = value;
}

static uint8_t get(uint32_t offset)
{
    return BACKUP_RAM[offset * 2];
}

void sat_host_init(void)
{
    uint32_t i;

    g_present = false;
    g_length = 0;
    for (i = 0; i < sizeof g_magic; i++) {
        if (get(REC_MAGIC + i) != (uint8_t)g_magic[i]) {
            return;
        }
    }
    g_present = true;
    put(REC_LENGTH, 0);
    put(REC_LENGTH + 1, 0);
    put(REC_STATUS, 1);
}

bool sat_host_present(void)
{
    return g_present;
}

uint8_t sat_host_command(int i)
{
    return g_present ? get(REC_COMMAND + (uint32_t)i) : 0;
}

void sat_host_printf(const char *format, ...)
{
    static char line[256];
    va_list args;
    const char *c;

    if (!g_present) {
        return;
    }
    va_start(args, format);
    vsnprintf(line, sizeof line, format, args);
    va_end(args);

    for (c = line; *c != '\0' && REC_TEXT + g_length < REC_END; c++) {
        put(REC_TEXT + g_length, (uint8_t)*c);
        g_length++;
    }
    put(REC_LENGTH, (uint8_t)(g_length >> 8));
    put(REC_LENGTH + 1, (uint8_t)g_length);
}

void sat_host_done(void)
{
    if (g_present) {
        put(REC_STATUS, 2);
    }
}
