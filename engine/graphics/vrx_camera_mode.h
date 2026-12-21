#ifndef VRX_GRAPHICS_VRX_CAMERA_MODE_H
#define VRX_GRAPHICS_VRX_CAMERA_MODE_H

/* The race cameras one key or button cycles through (D-CAMSW-1), the same
 * list on the PC (key V) and the Saturn (pad L). Looks only: no camera
 * reads or writes the race. */

typedef enum vrx_camera_mode {
    VRX_CAMERA_CHASE = 0,     /* behind the car (vrx_camera.h) */
    VRX_CAMERA_TOP_NORTH,     /* close top-down, north up (vrx_camera_top.h) */
    VRX_CAMERA_TOP_TURN,      /* close top-down, turns with the car */
    VRX_CAMERA_CIRCUIT,       /* whole circuit, tilted (overview) */
    VRX_CAMERA_MAP,           /* whole circuit, straight down */
    VRX_CAMERA_MODE_COUNT
} vrx_camera_mode;

/* Short name for messages and the command line ("chase", "top", ...). */
const char *vrx_camera_mode_name(int mode);

/* The mode after `mode`, back to the chase camera after the last. */
int vrx_camera_mode_next(int mode);

/* Mode for a name of vrx_camera_mode_name, or -1. */
int vrx_camera_mode_from_name(const char *name);

#endif /* VRX_GRAPHICS_VRX_CAMERA_MODE_H */
