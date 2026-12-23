/* The pause menu of a race (D-PAU-1). See vrx_pause.h. */

#include "graphics/vrx_pause.h"

void vrx_pause_open(vrx_pause *pause)
{
    pause->open = 1;
    pause->cursor = VRX_PAUSE_CONTINUE;
}

int vrx_pause_update(vrx_pause *pause, const vrx_menu_input *input)
{
    if (!pause->open) {
        return VRX_PAUSE_NONE;
    }
    if (input->confirm) {
        pause->open = 0;
        return pause->cursor;
    }
    if (input->back) {
        pause->open = 0;
        return VRX_PAUSE_CONTINUE;
    }
    if (input->down && pause->cursor + 1 < VRX_PAUSE_ITEMS) {
        pause->cursor++;
    } else if (input->up && pause->cursor > 0) {
        pause->cursor--;
    }
    return VRX_PAUSE_NONE;
}

const char *vrx_pause_name(int item)
{
    static const char *const names[VRX_PAUSE_ITEMS] = { "CONTINUE", "RESTART",
                                                        "QUIT" };

    return item >= 0 && item < VRX_PAUSE_ITEMS ? names[item] : "";
}
