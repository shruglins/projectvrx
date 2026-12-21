/* Race camera list (D-CAMSW-1). See vrx_camera_mode.h. */

#include "graphics/vrx_camera_mode.h"

#include <string.h>

static const char *const g_names[VRX_CAMERA_MODE_COUNT] = {
    "chase", "top", "top-rotate", "circuit", "map"
};

const char *vrx_camera_mode_name(int mode)
{
    return mode >= 0 && mode < VRX_CAMERA_MODE_COUNT ? g_names[mode] : "?";
}

int vrx_camera_mode_next(int mode)
{
    return mode + 1 >= VRX_CAMERA_MODE_COUNT || mode < 0 ? VRX_CAMERA_CHASE
                                                         : mode + 1;
}

int vrx_camera_mode_from_name(const char *name)
{
    int i;

    for (i = 0; i < VRX_CAMERA_MODE_COUNT; i++) {
        if (strcmp(name, g_names[i]) == 0) {
            return i;
        }
    }
    return -1;
}
