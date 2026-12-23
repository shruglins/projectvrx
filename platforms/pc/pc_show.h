#ifndef VRX_PLATFORMS_PC_PC_SHOW_H
#define VRX_PLATFORMS_PC_PC_SHOW_H

/* Intro, title screen, demo and podium on the PC (D-SHOW-1..3). They run
 * their own loops and never touch the game's race, replay, career or
 * options. All but the podium load another circuit in dry daylight: load the
 * race's again before racing, as main.c does after its menus. _WIN32 only. */

#include <stdint.h>

#include "ai/vrx_race.h"
#include "graphics/vrx_menu.h"

typedef struct pc_show_host {
    /* The keys' edges now; 1 when the game is to end (Esc, Q). */
    int (*poll)(vrx_menu_input *menu);
    int64_t (*now_us)(void);
    uint8_t *framebuffer;
} pc_show_host;

/* A key of the keyboard went down since the last call. */
int pc_show_any_key(void);

/* All return 0 when the game is to end. */
int pc_show_intro(const pc_show_host *host); /* then the title */
int pc_show_title(const pc_show_host *host); /* until Enter; demos between */
int pc_show_demo(const pc_show_host *host);  /* until a key, or a minute */
int pc_show_podium(const pc_show_host *host, const vrx_race *race);

#endif /* VRX_PLATFORMS_PC_PC_SHOW_H */
