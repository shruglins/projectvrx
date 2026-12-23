#ifndef VRX_GRAPHICS_VRX_QUADS_H
#define VRX_GRAPHICS_VRX_QUADS_H

/* World to screen quads in fixed point (S4-4, D-S4-5), for hardware that
 * draws flat quads in list order and neither clips nor sorts: the Saturn's
 * VDP1. Platform-free, so the PC tests cover it.
 *
 * A quad goes in as four view-space corners and comes out as zero or more
 * screen quads that are entirely in front of the camera and inside the
 * guard band. The caller adds quads from far to near. */

#include <stdint.h>

#include "graphics/vrx_palette.h"
#include "graphics/vrx_scene.h"
#include "math/fx32.h"
#include "math/fx_mat3.h"
#include "math/fx_vec3.h"

/* 90 degrees across, as on the PC: focal length = half the width.
 * VRX_SCREEN_WIDE (the Saturn disc, D-S5-34): the 352x240 mode. Its pixels
 * are 15/16 as wide as in the 320 mode (28.64 against 26.87 MHz dot clock),
 * so rows use a focal length 15/16 of the columns' to keep the shapes of the
 * 320x224 picture. */
#ifdef VRX_SCREEN_WIDE
#define VRX_QUADS_WIDTH    352
#define VRX_QUADS_HEIGHT   240
#define VRX_QUADS_FOCAL_Y  165 /* 176 * 15 / 16 */
#else
#define VRX_QUADS_WIDTH    320
#define VRX_QUADS_HEIGHT   224
#define VRX_QUADS_FOCAL_Y  160
#endif
#define VRX_QUADS_CENTER_X (VRX_QUADS_WIDTH / 2)
#define VRX_QUADS_CENTER_Y (VRX_QUADS_HEIGHT / 2)
#define VRX_QUADS_FOCAL    (VRX_QUADS_WIDTH / 2)
#define VRX_QUADS_NEAR     ((fx32)32768) /* 0.5 m */
/* Corners stay within 4 focal lengths of the centre: x -480..800,
 * y -528..752 (wide: x -528..880, y -540..780). VDP1 takes -1024..1023. */
#define VRX_QUADS_GUARD    (4 * VRX_QUADS_FOCAL)

/* 1: every screen position is worked out twice as fine, for a screen of
 * 2 * VRX_QUADS_WIDTH x 2 * VRX_QUADS_HEIGHT with the same view (the Saturn's
 * high-res races, D-OPT-2). Its guard band is 1.875 focal lengths: x
 * -308..1012, y -379..859. Read-only; the setter is for between pictures. */
extern int vrx_quads_double;
void vrx_quads_set_double(int on);

typedef struct vrx_view {
    fx32 pos[3];
    fx_turn yaw; /* + = toward +X; for the sky picture (D-SKY-1) */
    fx32 sin_yaw, cos_yaw;
    fx32 sin_pitch, cos_pitch;
    int steep; /* looks more than 44 degrees down (the top-down cameras,
                * D-CAMSW-2): things below and behind the camera show */
    int far;   /* the whole-circuit view (D-CAMSW-4): cars and trees are
                * a few pixels, drawn as one quad each. Set by the caller
                * after vrx_view_set, which clears it. */
    int back;  /* looks back along the lap (D-CRR-11): hills that hide cars
                * are looked for behind the near segment. As `far`. */
    /* The turns with the zoom (D-CRR-13), for x and y in view space: at
     * zoom 1 the same as cos_yaw, sin_yaw, cos_pitch and sin_pitch. */
    fx32 zoom; /* 0 = none */
    fx32 zoom_cos_yaw, zoom_sin_yaw, zoom_cos_pitch, zoom_sin_pitch;
} vrx_view;

/* A corner in view space (+X right, +Y up, +Z into the screen) and on the
 * screen. sx and sy are valid only when no VRX_CODE_CLIP bit is set. */
typedef struct vrx_view_vertex {
    fx32 x, y, z;
    int16_t sx, sy;
    uint16_t code; /* VRX_CODE_* */
    uint16_t light; /* at night (vrx_night.h): its level once worked out,
                     * VRX_LIGHT_UNKNOWN before */
} vrx_view_vertex;

#define VRX_LIGHT_UNKNOWN 0xFFFF

enum {
    VRX_CODE_LEFT = 1, VRX_CODE_RIGHT = 2, VRX_CODE_ABOVE = 4,
    VRX_CODE_BELOW = 8, /* outside that edge of the screen */
    VRX_CODE_NEAR = 16, /* closer than the near plane, or behind */
    VRX_CODE_GUARD_LEFT = 32, VRX_CODE_GUARD_RIGHT = 64,
    VRX_CODE_GUARD_ABOVE = 128, VRX_CODE_GUARD_BELOW = 256,
    VRX_CODE_CLIP = 16 + 32 + 64 + 128 + 256
};

typedef struct vrx_quad {
    int16_t v[4][2]; /* x, y */
    uint16_t color;  /* colour word: vrx_color and shade (vrx_palette.h) */
    uint16_t light;  /* only at night: light at the corners, 0..15, four
                      * bits each, v[0] in the lowest */
} vrx_quad;

typedef struct vrx_quad_list {
    vrx_quad *quads; /* caller's storage */
    uint16_t capacity;
    uint16_t count;
    uint16_t dropped; /* quads that did not fit */
    uint16_t lights;  /* night: those in reach of what is added next, one bit
                       * each (vrx_night_reach); 0 by day. Here and not in
                       * vrx_night.c because two CPUs may fill a list each */
} vrx_quad_list;

/* Light at a corner at night, 0..15, worked out once (vrx_night_view). */
unsigned vrx_view_light(const vrx_quad_list *list,
                        const vrx_view_vertex *vertex);

/* Camera of a scene with camera_follow == 0 (the chase camera's output). */
void vrx_view_set(vrx_view *view, const vrx_render_scene *scene);

/* Screen row of the horizon, clamped to 0..VRX_QUADS_HEIGHT (twice that with
 * vrx_quads_double). */
int vrx_view_horizon(const vrx_view *view);

/* For a steep view (view->steep): whether something within `reach` of the
 * ground point (x, z) can be in the picture. Tests the 90 degree field
 * across and the rows, with room for things up to 8 m tall and for ground
 * up to 8 m above or below the camera's. Conservative. */
int vrx_view_steep_visible(const vrx_view *view, fx32 x, fx32 z, fx32 reach);

/* World point -> view space, outcode and, when nothing needs clipping,
 * screen position. */
void vrx_view_point(const vrx_view *view, fx32 x, fx32 y, fx32 z,
                    vrx_view_vertex *out);

/* The same for a point already in view space (out->x, y, z set). */
void vrx_view_project(vrx_view_vertex *vertex);

/* A local frame (a car, a piece of scenery) seen from the camera: straight
 * from local to view space, one step instead of two. */
typedef struct vrx_frame {
    fx32 m[12];  /* rows of vrx_fx32_transform: view x, y, z */
    fx_vec3 eye; /* the camera in local coordinates */
} vrx_frame;

/* R: local -> world rotation, columns = local axes; position: the frame's
 * origin in the world. */
void vrx_frame_set(vrx_frame *f, const vrx_view *view, const fx_mat3 *R,
                   const fx32 position[3]);

/* Local point -> as vrx_view_point. */
void vrx_frame_point(const vrx_frame *f, fx32 x, fx32 y, fx32 z,
                     vrx_view_vertex *out);

/* A frame for meshes in whole centimetres that are not turned (D-SFD-3):
 * vrx_frame_point then takes centimetres, as plain integers. The axes are the
 * same for every such mesh of a picture, so set them once and only move the
 * frame from mesh to mesh. Does not set f->eye. */
void vrx_frame_set_cm(vrx_frame *f, const vrx_view *view);
void vrx_frame_move(vrx_frame *f, const vrx_view *view, fx32 x, fx32 y,
                    fx32 z);

void vrx_quad_list_init(vrx_quad_list *list, vrx_quad *storage,
                        uint16_t capacity);

/* Clip and append one convex quad, corners in order around it. Repeat a
 * corner for a triangle. Returns the number of screen quads added. */
int vrx_quad_add(vrx_quad_list *list, const vrx_view_vertex *a,
                 const vrx_view_vertex *b, const vrx_view_vertex *c,
                 const vrx_view_vertex *d, uint16_t color);

#endif /* VRX_GRAPHICS_VRX_QUADS_H */
