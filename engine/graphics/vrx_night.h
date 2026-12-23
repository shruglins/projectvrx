#ifndef VRX_GRAPHICS_VRX_NIGHT_H
#define VRX_GRAPHICS_VRX_NIGHT_H

/* Night races (D-NGT-1..4): dark colours, the headlights of the player's car
 * and the two nearest, street lamps, and stars. Looks only: the race never
 * reads this.
 *
 * The light is one number per point, worked out again for every picture from
 * a small table of the beam's shape. The Saturn asks for it at the corners of
 * its quads (vrx_quads.c) and VDP1 blends between them (Gouraud shading); the
 * PC asks for it at every pixel (vrx_render.c). */

#include <stdint.h>

#include "graphics/vrx_palette.h"
#include "graphics/vrx_quads.h"
#include "graphics/vrx_scene.h"
#include "math/fx32.h"

/* Light at the corners of a quad: 0 = the dark, 15 = in the beam. */
#define VRX_NIGHT_LEVELS 16

/* Barrier panels and trees further away than this are nearly black and not
 * drawn on the Saturn (a zoom brings them nearer). */
#define VRX_NIGHT_FAR ((fx32)(80 * 65536))

/* Read-only: 1 between vrx_night_set(1) and vrx_night_set(0). */
extern int vrx_night_on;

/* May a circuit be raced at night? The asphalt ones. */
int vrx_night_circuit(int circuit);

/* Night on or off for what is drawn from now on. The menus are day. */
void vrx_night_set(int on);

/* The lamps of a circuit, headlights off. After every vrx_circuit_load. */
void vrx_night_init(int circuit);

/* The cars of the next picture: chooses the headlights that light the road.
 * overview: the whole-circuit cameras, an even, brighter night without
 * beams (the cars are a few pixels there). */
void vrx_night_cars(const vrx_render_scene *player,
                    const vrx_render_scene *opponents, int count,
                    int overview);

/* ---- Corners of quads (Saturn) ----------------------------------------- */

/* The camera of the next quads. After vrx_night_cars. */
void vrx_night_view(const vrx_view *view);

/* What is drawn next lies inside this box in view space, and the light of
 * car `owner` (0 = the player's, 1 = the first opponent, ...) does not fall
 * on that car itself. Only lights that reach the box are looked at for what
 * is added to the list from then on; returns how many. Most of what is drawn
 * at night is out of every light, and then no corner costs anything. */
#define VRX_NIGHT_NOBODY (-1)
int vrx_night_reach(vrx_quad_list *list, fx32 x0, fx32 x1, fx32 z0, fx32 z1,
                    int owner);
int vrx_night_reach_quad(vrx_quad_list *list, const vrx_view_vertex *a,
                         const vrx_view_vertex *b, const vrx_view_vertex *c,
                         const vrx_view_vertex *d, fx32 margin);

/* Every light again. */
void vrx_night_reach_all(vrx_quad_list *list);

/* Read-only: the four levels of a quad out of every light. */
extern uint16_t vrx_night_unlit;

/* Light at a point in view space, 0..VRX_NIGHT_LEVELS - 1, from these lights
 * (vrx_quad_list lights). */
unsigned vrx_night_level(unsigned lights, const vrx_view_vertex *v);

/* May one of these lights reach a road piece with this middle (view space)?
 * Then it is cut into strips (vrx_road_quads.c). */
int vrx_night_near(unsigned lights, fx32 x, fx32 y, fx32 z);

/* Too far away in the dark to be worth drawing: barriers and trees, and
 * twice as far the road. */
int vrx_night_hides(fx32 depth);
fx32 vrx_night_far(void); /* that depth; INT32_MAX by day */

/* The stars, before anything else is added. */
void vrx_night_stars_add(vrx_quad_list *list, const vrx_view *view);

/* ---- Colours ----------------------------------------------------------- */

/* A colour word in light 0..VRX_NIGHT_FULL. Lamps and the lights of the cars
 * keep their own colour (vrx_night_glows). */
#define VRX_NIGHT_FULL 255
void vrx_night_rgb(uint16_t word, unsigned light, uint8_t out[3]);
int vrx_night_glows(vrx_color color);

/* Light everywhere, before headlights and lamps, 0..VRX_NIGHT_FULL. */
unsigned vrx_night_floor(void);

/* Red, green and blue in 1/256 of the daytime colour: in the dark, and what
 * full light adds. */
extern const int16_t vrx_night_dark[3], vrx_night_add[3];

/* ---- For drawing pixel by pixel (PC) ------------------------------------ */

#define VRX_NIGHT_BEAM_M     36 /* length of the beam, m */
#define VRX_NIGHT_BEAM_ROWS  (2 * VRX_NIGHT_BEAM_M + 1) /* every 0.5 m */
#define VRX_NIGHT_BEAM_COLS  34 /* to the side, every 0.5 m */
#define VRX_NIGHT_LAMP_M     11 /* radius of the pool of a lamp, m */
#define VRX_NIGHT_LAMP_STEPS 64 /* over the square of the radius */
#define VRX_NIGHT_MAX_LIGHTS 7

typedef struct vrx_night_light {
    fx32 pos[3];       /* m, world; y = the road there */
    fx32 dir_x, dir_z; /* of a beam, unit length; both 0 for a lamp */
    fx32 slope;        /* rise of the beam per metre: the car's pitch */
    int owner;         /* car it belongs to, VRX_NIGHT_NOBODY for a lamp */
    int gain;          /* 0..256 */
} vrx_night_light;

/* The lights of this picture. */
int vrx_night_lights(const vrx_night_light **lights);

/* Strength 0..255 by distance ahead and to the side; of a lamp by the
 * square of the distance. */
extern uint8_t vrx_night_beam[VRX_NIGHT_BEAM_ROWS][VRX_NIGHT_BEAM_COLS];
extern uint8_t vrx_night_pool[VRX_NIGHT_LAMP_STEPS + 1];

/* Full below this height over the road, none VRX_NIGHT_FADE_M higher; none
 * further below than VRX_NIGHT_BELOW_M (the road under a bridge). */
#define VRX_NIGHT_LOW_M   ((fx32)(65536 * 6 / 5))
#define VRX_NIGHT_FADE_M  ((fx32)(3 * 65536))
#define VRX_NIGHT_BELOW_M ((fx32)(5 * 65536 / 2))

/* ---- Lamp posts and stars ------------------------------------------------ */

#define VRX_NIGHT_MAX_LAMPS 8
#define VRX_NIGHT_POST_M    ((fx32)(6 * 65536))

typedef struct vrx_night_lamp {
    fx32 foot[3]; /* m: the post, behind the barrier */
    fx32 head[2]; /* x, z of the end of the arm */
    fx32 pool[3]; /* m: the middle of the light on the road */
} vrx_night_lamp;

/* The lamp posts of the circuit; 0 by day. */
int vrx_night_lamps(const vrx_night_lamp **lamps);

#define VRX_NIGHT_STARS 96
/* Directions of unit length. */
const fx32 (*vrx_night_stars(void))[3];

#endif /* VRX_GRAPHICS_VRX_NIGHT_H */
