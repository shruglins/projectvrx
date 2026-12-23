#ifndef VRX_PLATFORMS_PC_PC_SPLIT_H
#define VRX_PLATFORMS_PC_PC_SPLIT_H

/* The race of two players on a split screen (D-TWO-3): player 1 above with
 * W A S D (B looks back), player 2 below with the arrows (right Shift looks
 * back). Enter pauses for both. Windows only. */

#include <stdint.h>

#include "audio/vrx_sound.h"

enum {
    PC_SPLIT_CLOSE = 0, /* Esc, Q or the window closed: leave the game */
    PC_SPLIT_MENU,      /* QUIT in the pause menu */
    PC_SPLIT_DONE       /* finished: place[] is filled in */
};

typedef struct pc_split {
    int circuit;         /* loaded, in its weather and light */
    int car[2];          /* vrx_car_model_id of each player */
    uint8_t *fb;         /* VRX_RENDER_WIDTH x VRX_RENDER_HEIGHT, RGB888 */
    vrx_sound *sound;    /* the game's */
    int64_t (*now_us)(void);
    int place[2], cars;  /* out */
} pc_split;

int pc_split_race(pc_split *s);

#endif /* VRX_PLATFORMS_PC_PC_SPLIT_H */
