#ifndef VRX_SAT_HOST_H
#define VRX_SAT_HOST_H

/* Link to the test runner on the PC (tools/saturn_run.ps1, D-S4-12).
 *
 * The runner starts the emulator with a private copy of the console's
 * backup RAM that carries a marker plus a command, and reads back the text
 * the disc writes there. Without the marker every function here does
 * nothing, so the disc never touches the save games of a real console. */

#include <stdbool.h>
#include <stdint.h>

#define SAT_HOST_COMMAND_LEN 8

/* Look for the marker. Call once, first. */
void sat_host_init(void);

bool sat_host_present(void);

/* Byte i of the runner's command; 0 without a runner. */
uint8_t sat_host_command(int i);

/* Append printf text to the report. */
void sat_host_printf(const char *format, ...)
    __attribute__((format(printf, 1, 2)));

/* Tell the runner the report is complete. */
void sat_host_done(void);

#endif /* VRX_SAT_HOST_H */
