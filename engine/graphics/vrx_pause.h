#ifndef VRX_GRAPHICS_VRX_PAUSE_H
#define VRX_GRAPHICS_VRX_PAUSE_H

/* The pause menu of a race (owner task 2026-12-23, D-PAU-1): CONTINUE,
 * RESTART, QUIT. The state only; the backend stops the race while it is
 * open, draws the names and does what is picked. No heap, no I/O. */

#include "graphics/vrx_menu.h"

enum {
    VRX_PAUSE_NONE = -1, /* nothing picked yet */
    VRX_PAUSE_CONTINUE = 0,
    VRX_PAUSE_RESTART,   /* the same race from the grid, nothing counted */
    VRX_PAUSE_QUIT,      /* to the menus; a career race counts as last */
    VRX_PAUSE_ITEMS
};

typedef struct vrx_pause {
    int open;
    int cursor;
} vrx_pause;

/* Open on CONTINUE. */
void vrx_pause_open(vrx_pause *pause);

/* One picture while it is open: up and down move (no wrap round), confirm
 * picks, back is CONTINUE. Returns what was picked and closes, or
 * VRX_PAUSE_NONE. */
int vrx_pause_update(vrx_pause *pause, const vrx_menu_input *input);

const char *vrx_pause_name(int item);

#endif /* VRX_GRAPHICS_VRX_PAUSE_H */
