#ifndef VRX_GRAPHICS_VRX_TV_CAMERA_H
#define VRX_GRAPHICS_VRX_TV_CAMERA_H

/* The cameras of the replay (D-CRR-13), as at a grand prix: fixed places
 * round the circuit, four kinds in turn, each turning after the player's car
 * while it passes. Placed from the track data of the loaded circuit, beyond
 * the barriers, clear of trees and of every other piece of road, where they
 * see the most of their stretch. Fixed point, shared by both platforms. */

#include <stdint.h>

#include "core/vrx_sim.h"
#include "graphics/vrx_scene.h"
#include "world/vrx_scenery.h"

typedef enum vrx_tv_kind {
    VRX_TV_PAN = 0, /* beside the track, turns with the car */
    VRX_TV_ZOOM,    /* a long lens that keeps the car the same size */
    VRX_TV_LOW,     /* just over the barrier, close to the road */
    VRX_TV_CRANE,   /* high above */
    VRX_TV_KINDS
} vrx_tv_kind;

#define VRX_TV_MAX_SHOTS 24

typedef struct vrx_tv_shot {
    fx32 position[3];
    int16_t segment; /* it stands beside this one */
    int16_t from;    /* first segment of its stretch */
    uint8_t kind;    /* vrx_tv_kind */
    uint8_t seen;    /* samples of its stretch it sees, of VRX_TV_SAMPLES */
} vrx_tv_shot;

#define VRX_TV_SAMPLES 8

typedef struct vrx_tv_cameras {
    int count; /* 0 = none could be placed: use the chase camera */
    int active;
    int started;
    uint32_t cut_tick; /* when the active one took over */
    vrx_tv_shot shot[VRX_TV_MAX_SHOTS]; /* in driving order */
} vrx_tv_cameras;

/* For the loaded circuit, after vrx_scenery_init. */
void vrx_tv_cameras_place(vrx_tv_cameras *tv);

/* The camera fields of `scene` for the car's place; 1 when the picture cuts
 * to another camera. Does nothing with count 0. */
int vrx_tv_cameras_update(vrx_tv_cameras *tv, const vrx_sim_state *sim,
                          vrx_render_scene *scene);

#endif /* VRX_GRAPHICS_VRX_TV_CAMERA_H */
