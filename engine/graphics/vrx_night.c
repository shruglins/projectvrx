/* Night races (D-NGT-1..4). See vrx_night.h. */

#include "graphics/vrx_night.h"

#include <stddef.h>
#include <string.h>

#include "graphics/vrx_road_marks.h"
#include "math/fx_trig.h"
#include "math/fx_vec3.h"
#include "world/vrx_circuits.h"
#include "world/vrx_track.h"

#define CM(x) ((fx32)((x) * 65536 / 100))

int vrx_night_on;

const int16_t vrx_night_dark[3] = { 51, 59, 92 };
const int16_t vrx_night_add[3] = { 371, 348, 256 };

uint8_t vrx_night_beam[VRX_NIGHT_BEAM_ROWS][VRX_NIGHT_BEAM_COLS];
uint8_t vrx_night_pool[VRX_NIGHT_LAMP_STEPS + 1];

/* The other cars that light the road. One that is no longer among the
 * nearest fades out before its place goes to the next. */
#define OTHER_CARS  2
#define OTHER_REACH ((fx32)(70 * 65536)) /* m from the player's car */
#define FADE_TICKS  16
#define FAR_LAMP    ((fx32)(90 * 65536)) /* from the player's car: dark */
#define FULL_LAMP   ((fx32)(60 * 65536)) /* and full */
#define NOSE        CM(200) /* headlights before the middle of the car */
#define RIDE_HEIGHT CM(50)  /* car position over the road */
#define OVERVIEW_LIGHT 85   /* of VRX_NIGHT_FULL */

typedef struct beam_slot {
    int car;  /* opponent, -1 = none */
    int gain; /* 0..256 */
} beam_slot;

static beam_slot g_slot[OTHER_CARS];
static uint32_t g_tick; /* of the last vrx_night_cars */
static int g_overview;

static vrx_night_light g_light[VRX_NIGHT_MAX_LIGHTS];
static int g_light_count;

static vrx_night_lamp g_lamp[VRX_NIGHT_MAX_LAMPS];
static int g_lamp_count;
static fx32 g_star[VRX_NIGHT_STARS][3];
static int g_tables_ready;

/* A light as seen from the camera: a point (x, y, z) in view space is
 * ahead[0] x + ahead[1] y + ahead[2] z + ahead[3] m along the beam, and so on
 * to the side; height as well, without x. */
typedef struct view_light {
    fx32 x0, x1, z0, z1; /* nothing is lit outside this box (x at zoom 1) */
    fx32 ahead[4], side[4], height;
    fx32 slope;
    int gain;
    int lamp;
} view_light;

static view_light g_view_light[VRX_NIGHT_MAX_LIGHTS];
static int g_view_count;
static fx32 g_up_y, g_up_z; /* view space -> height */
static fx32 g_far;          /* vrx_night_hides */

/* ---- Tables ------------------------------------------------------------- */

/* t * t * (3 - 2 t) for t in 0..1024 */
static int smooth(int t)
{
    t = t < 0 ? 0 : t > 1024 ? 1024 : t;
    return (int)(((int64_t)t * t * (3 * 1024 - 2 * t)) >> 20);
}

static void tables_build(void)
{
    uint32_t seed = 1998;
    int i, k;

    /* A low beam: 1.3 m to each side at the car and 0.3 m more for every
     * metre ahead, with a soft edge; dim right before the car, full from 3
     * to 8 m, then fading out to the end. */
    for (i = 0; i < VRX_NIGHT_BEAM_ROWS; i++) {
        int cm = i * 50;
        int half = 130 + cm * 3 / 10;
        int left = 1024 * (VRX_NIGHT_BEAM_M * 100 - cm) /
                   (VRX_NIGHT_BEAM_M * 100 - 800);
        int along = cm < 300   ? 461 + 563 * cm / 300
                    : cm < 800 ? 1024
                               : left * (717 + 307 * left / 1024) / 1024;

        for (k = 0; k < VRX_NIGHT_BEAM_COLS; k++) {
            int edge = 1536 - k * 50 * 1138 / half; /* 1 up to 0.45 of
                                                     * half, 0 at 1.35 */

            vrx_night_beam[i][k] =
                (uint8_t)(smooth(edge) * along / 1024 * 255 / 1024);
        }
    }
    for (i = 0; i <= VRX_NIGHT_LAMP_STEPS; i++) {
        uint32_t rem;
        uint32_t r = fx32_sqrt_floor(
            (uint32_t)i * 65536u / VRX_NIGHT_LAMP_STEPS, &rem);

        vrx_night_pool[i] =
            (uint8_t)(smooth(1024 - (int)(r >> 6)) * 205 / 1024);
    }
    /* Stars from 3 to 40 degrees up, more of them low, where the chase
     * camera looks. */
    for (i = 0; i < VRX_NIGHT_STARS; i++) {
        fx_turn yaw, up;
        uint32_t a, b;

        seed = seed * 1664525u + 1013904223u;
        yaw = (fx_turn)(seed >> 16);
        seed = seed * 1664525u + 1013904223u;
        a = seed >> 24;
        seed = seed * 1664525u + 1013904223u;
        b = seed >> 24;
        up = (fx_turn)(546 + 6700 * (a < b ? a : b) / 256);
        g_star[i][0] = fx32_mul(fx_sin(yaw), fx_cos(up));
        g_star[i][1] = fx_sin(up);
        g_star[i][2] = fx32_mul(fx_cos(yaw), fx_cos(up));
    }
    g_tables_ready = 1;
}

/* ---- Lamps --------------------------------------------------------------- */

typedef struct lamp_place {
    uint8_t circuit;
    int8_t side;     /* +1 right, -1 left */
    int16_t segment; /* negative: before the start line */
} lamp_place;

/* The start straight of the test circuit, and Maple Valley's lower road on
 * both sides of its bridge (over segment 267). */
static const lamp_place g_places[] = {
    { VRX_CIRCUIT_TEST, 1, -20 },
    { VRX_CIRCUIT_TEST, -1, 0 },
    { VRX_CIRCUIT_TEST, 1, 20 },
    { VRX_CIRCUIT_TEST, -1, 40 },
    { VRX_CIRCUIT_MAPLE_VALLEY, 1, 257 },
    { VRX_CIRCUIT_MAPLE_VALLEY, -1, 277 }
};

static void lamp_add(const lamp_place *p)
{
    const vrx_track_segment *segs = vrx_track_segments();
    int n = vrx_track_get()->header.segment_count;
    const vrx_track_segment *a = &segs[(p->segment + n) % n];
    const vrx_track_segment *b = &segs[(p->segment + n + 1) % n];
    fx_vec3 d = { b->center[0] - a->center[0], 0,
                  b->center[2] - a->center[2] };
    fx32 post = (a->width >> 1) + a->barrier + CM(60);
    fx32 pool = post > 11 * VRX_ONE ? 5 * VRX_ONE : 3 * VRX_ONE;
    fx32 out[2]; /* from the middle of the road to the post */
    vrx_night_lamp *l = &g_lamp[g_lamp_count++];
    int i;

    (void)fx_vec3_normalize(&d);
    out[0] = p->side * d.z;
    out[1] = -p->side * d.x;
    for (i = 0; i < 2; i++) {
        l->foot[2 * i] = a->center[2 * i] + fx32_mul(out[i], post);
        l->head[i] = l->foot[2 * i] - fx32_mul(out[i], 2 * VRX_ONE);
        l->pool[2 * i] = a->center[2 * i] + fx32_mul(out[i], pool);
    }
    l->foot[1] = l->pool[1] = a->center[1];
}

int vrx_night_circuit(int circuit)
{
    const vrx_circuit *c = vrx_circuit_get(circuit);

    return c != NULL && c->road_marks == VRX_ROAD_MARKS_ASPHALT;
}

void vrx_night_set(int on)
{
    vrx_night_on = on != 0;
}

void vrx_night_init(int circuit)
{
    int i;

    if (!g_tables_ready) {
        tables_build();
    }
    for (i = 0; i < OTHER_CARS; i++) {
        g_slot[i].car = -1;
        g_slot[i].gain = 0;
    }
    g_tick = 0;
    g_overview = 0;
    g_light_count = g_view_count = 0;
    g_lamp_count = 0;
    if (vrx_track_get() == NULL) {
        return;
    }
    for (i = 0; i < (int)(sizeof g_places / sizeof g_places[0]); i++) {
        if (g_places[i].circuit == circuit) {
            lamp_add(&g_places[i]);
        }
    }
}

int vrx_night_lamps(const vrx_night_lamp **lamps)
{
    *lamps = g_lamp;
    return vrx_night_on ? g_lamp_count : 0;
}

const fx32 (*vrx_night_stars(void))[3]
{
    return (const fx32(*)[3])g_star;
}

/* ---- The lights of a picture --------------------------------------------- */

/* Distance on the ground, at most 6 % too long. */
static fx32 ground_distance(const fx32 a[3], const fx32 b[3])
{
    fx32 dx = a[0] - b[0], dz = a[2] - b[2];

    dx = dx < 0 ? -dx : dx;
    dz = dz < 0 ? -dz : dz;
    return dx > dz ? dx + dz / 3 : dz + dx / 3;
}

static void headlights_add(const vrx_render_scene *car, int gain)
{
    vrx_night_light *l;

    if (gain <= 0 || g_light_count >= VRX_NIGHT_MAX_LIGHTS) {
        return;
    }
    l = &g_light[g_light_count++];
    l->dir_x = fx_sin(car->car_yaw);
    l->dir_z = fx_cos(car->car_yaw);
    l->pos[0] = car->car_position[0] + fx32_mul(l->dir_x, NOSE);
    l->pos[1] = car->car_position[1] - RIDE_HEIGHT;
    l->pos[2] = car->car_position[2] + fx32_mul(l->dir_z, NOSE);
    l->slope = fx_sin(car->car_pitch);
    l->gain = gain;
}

/* The nearest OTHER_CARS opponents to the player, -1 for none. */
static void nearest_cars(const vrx_render_scene *player,
                         const vrx_render_scene *opponents, int count,
                         int want[OTHER_CARS])
{
    fx32 best[OTHER_CARS];
    int i, k;

    for (k = 0; k < OTHER_CARS; k++) {
        want[k] = -1;
        best[k] = OTHER_REACH;
    }
    for (i = 0; i < count; i++) {
        fx32 d = ground_distance(player->car_position,
                                 opponents[i].car_position);
        int car = i;

        for (k = 0; k < OTHER_CARS; k++) {
            if (d < best[k]) {
                fx32 t = best[k];
                int c = want[k];

                best[k] = d;
                want[k] = car;
                d = t;
                car = c;
            }
        }
    }
}

static void slots_update(const int want[OTHER_CARS], int count, int step)
{
    int i, k;

    for (k = 0; k < OTHER_CARS; k++) {
        beam_slot *s = &g_slot[k];
        int wanted = 0;

        if (s->car >= count) {
            s->car = -1;
        }
        for (i = 0; i < OTHER_CARS; i++) {
            wanted |= s->car >= 0 && want[i] == s->car;
        }
        s->gain += wanted ? step : -step;
        s->gain = s->gain > 256 ? 256 : s->gain;
        if (s->car < 0 || s->gain <= 0) {
            s->car = -1;
            s->gain = 0;
            for (i = 0; i < OTHER_CARS && s->car < 0; i++) {
                int taken = 0, j;

                for (j = 0; j < OTHER_CARS; j++) {
                    taken |= want[i] >= 0 && g_slot[j].car == want[i];
                }
                if (!taken) {
                    s->car = want[i];
                }
            }
            /* From the first picture on; later ones fade in. */
            s->gain = s->car >= 0 && step >= 256 ? 256 : 0;
        }
    }
}

void vrx_night_cars(const vrx_render_scene *player,
                    const vrx_render_scene *opponents, int count,
                    int overview)
{
    int want[OTHER_CARS], i, step;

    g_light_count = 0;
    g_overview = overview;
    if (!vrx_night_on || overview) {
        return;
    }
    if (opponents == NULL) {
        count = 0;
    }
    /* A new race, or its first picture: no fading. */
    step = player->sim_tick < g_tick || g_tick == 0
               ? 256
               : (int)(player->sim_tick - g_tick < FADE_TICKS
                           ? player->sim_tick - g_tick
                           : FADE_TICKS) *
                     (256 / FADE_TICKS);
    g_tick = player->sim_tick;
    nearest_cars(player, opponents, count, want);
    slots_update(want, count, step);

    headlights_add(player, 256);
    for (i = 0; i < OTHER_CARS; i++) {
        if (g_slot[i].car >= 0) {
            headlights_add(&opponents[g_slot[i].car], g_slot[i].gain);
        }
    }
    for (i = 0; i < g_lamp_count; i++) {
        fx32 d = ground_distance(player->car_position, g_lamp[i].pool);
        vrx_night_light *l;

        if (d >= FAR_LAMP || g_light_count >= VRX_NIGHT_MAX_LIGHTS) {
            continue;
        }
        l = &g_light[g_light_count++];
        memcpy(l->pos, g_lamp[i].pool, sizeof l->pos);
        l->dir_x = l->dir_z = l->slope = 0;
        l->gain = d <= FULL_LAMP
                      ? 256
                      : (int)((FAR_LAMP - d) / ((FAR_LAMP - FULL_LAMP) / 256));
    }
}

int vrx_night_lights(const vrx_night_light **lights)
{
    *lights = g_light;
    return vrx_night_on ? g_light_count : 0;
}

unsigned vrx_night_floor(void)
{
    return g_overview ? OVERVIEW_LIGHT : 0;
}

/* ---- Corners of quads ----------------------------------------------------- */

static inline fx32 mul2(fx32 a, fx32 b, fx32 c, fx32 d)
{
    return (fx32)(((int64_t)a * b + (int64_t)c * d) >> 16);
}

static inline fx32 along(const fx32 k[4], fx32 x, fx32 y, fx32 z)
{
    return (fx32)(((int64_t)k[0] * x + (int64_t)k[1] * y +
                   (int64_t)k[2] * z) >> 16) + k[3];
}

/* The ground direction (dx, dz) as a function of view space, 0 at the light. */
static void axis_set(fx32 out[4], const vrx_view *v, const fx32 from[3],
                     fx32 dx, fx32 dz)
{
    fx32 ahead = mul2(dx, v->sin_yaw, dz, v->cos_yaw);

    out[0] = mul2(dx, v->cos_yaw, dz, -v->sin_yaw);
    out[1] = -fx32_mul(ahead, v->sin_pitch);
    out[2] = fx32_mul(ahead, v->cos_pitch);
    out[3] = mul2(v->pos[0] - from[0], dx, v->pos[2] - from[2], dz);
    if (v->zoom > 0) { /* view space is stretched to the sides and up */
        out[0] = fx32_div(out[0], v->zoom);
        out[1] = fx32_div(out[1], v->zoom);
    }
}

/* Grow the box by a point `f` m along the light and `side` m beside it. */
static void box_add(view_light *v, const vrx_view *view,
                    const vrx_night_light *l, fx32 f, fx32 side)
{
    int lamp = v->lamp;
    fx32 dir_x = lamp ? 0 : l->dir_x, dir_z = lamp ? VRX_ONE : l->dir_z;
    fx32 dx = l->pos[0] - view->pos[0] + mul2(dir_x, f, dir_z, side);
    fx32 dz = l->pos[2] - view->pos[2] + mul2(dir_z, f, -dir_x, side);
    fx32 x = mul2(dx, view->zoom_cos_yaw, dz, -view->zoom_sin_yaw);
    fx32 z = mul2(mul2(dx, view->sin_yaw, dz, view->cos_yaw),
                  view->cos_pitch, l->pos[1] - view->pos[1],
                  view->sin_pitch);

    v->x0 = x < v->x0 ? x : v->x0;
    v->x1 = x > v->x1 ? x : v->x1;
    v->z0 = z < v->z0 ? z : v->z0;
    v->z1 = z > v->z1 ? z : v->z1;
}

static void box_set(view_light *v, const vrx_view *view,
                    const vrx_night_light *l)
{
    fx32 pitch = view->sin_pitch < 0 ? -view->sin_pitch : view->sin_pitch;
    /* What is lit is up to 4.2 m higher than the light, more on a slope. */
    fx32 up = 8 * pitch;

    v->x0 = v->z0 = INT32_MAX;
    v->x1 = v->z1 = INT32_MIN;
    if (v->lamp) {
        fx32 r = VRX_NIGHT_LAMP_M * VRX_ONE;

        box_add(v, view, l, -r, -r);
        box_add(v, view, l, -r, r);
        box_add(v, view, l, r, -r);
        box_add(v, view, l, r, r);
    } else {
        fx32 end = VRX_NIGHT_BEAM_M * VRX_ONE;

        box_add(v, view, l, 0, -2 * VRX_ONE);
        box_add(v, view, l, 0, 2 * VRX_ONE);
        box_add(v, view, l, end, -17 * VRX_ONE);
        box_add(v, view, l, end, 17 * VRX_ONE);
    }
    v->z0 -= up;
    v->z1 += up;
}

void vrx_night_view(const vrx_view *view)
{
    int i;

    g_view_count = 0;
    if (!vrx_night_on) {
        return;
    }
    g_up_y = view->cos_pitch;
    g_up_z = view->sin_pitch;
    g_far = g_overview ? INT32_MAX : VRX_NIGHT_FAR;
    if (view->zoom > 0) {
        g_up_y = fx32_div(g_up_y, view->zoom);
        g_far = fx32_mul(g_far, view->zoom); /* saturates */
    }
    for (i = 0; i < g_light_count; i++) {
        const vrx_night_light *l = &g_light[i];
        view_light *v = &g_view_light[g_view_count++];

        v->lamp = l->dir_x == 0 && l->dir_z == 0;
        v->gain = l->gain;
        v->slope = l->slope;
        v->height = view->pos[1] - l->pos[1];
        if (v->lamp) {
            axis_set(v->ahead, view, l->pos, 0, VRX_ONE);
            axis_set(v->side, view, l->pos, VRX_ONE, 0);
        } else {
            axis_set(v->ahead, view, l->pos, l->dir_x, l->dir_z);
            axis_set(v->side, view, l->pos, l->dir_z, -l->dir_x);
        }
        box_set(v, view, l);
        if (v->z1 < VRX_QUADS_NEAR) {
            g_view_count--; /* all of it behind the camera */
        }
    }
}

int vrx_night_hides(fx32 depth)
{
    return vrx_night_on && depth > g_far;
}

/* Up to a sum of 255, at least 0: a tall thing gets less light at the top. */
static int height_fade(int light, fx32 height)
{
    if (height > VRX_NIGHT_LOW_M) {
        height -= VRX_NIGHT_LOW_M;
        return height >= VRX_NIGHT_FADE_M
                   ? 0
                   : light - (int)((int64_t)light * height / VRX_NIGHT_FADE_M);
    }
    return height < -VRX_NIGHT_BELOW_M ? 0 : light;
}

unsigned vrx_night_level(const vrx_view_vertex *v)
{
    const view_light *l = g_view_light;
    const view_light *end = l + g_view_count;
    int sum = (int)vrx_night_floor();

    for (; l < end; l++) {
        fx32 f, s;
        int light;

        if (v->z < l->z0 || v->z > l->z1 || v->x < l->x0 || v->x > l->x1) {
            continue;
        }
        f = along(l->ahead, v->x, v->y, v->z);
        if (l->lamp) {
            if (f <= -VRX_NIGHT_LAMP_M * VRX_ONE ||
                f >= VRX_NIGHT_LAMP_M * VRX_ONE) {
                continue;
            }
            s = along(l->side, v->x, v->y, v->z);
            if (s <= -VRX_NIGHT_LAMP_M * VRX_ONE ||
                s >= VRX_NIGHT_LAMP_M * VRX_ONE) {
                continue;
            }
            {
                int32_t a = f >> 8, b = s >> 8; /* squares in Q16 */
                uint32_t i = (uint32_t)(a * a + b * b) /
                             (VRX_NIGHT_LAMP_M * VRX_NIGHT_LAMP_M * 65536u /
                              VRX_NIGHT_LAMP_STEPS);

                light = i < VRX_NIGHT_LAMP_STEPS ? vrx_night_pool[i] : 0;
            }
        } else {
            if ((uint32_t)f >= (uint32_t)VRX_NIGHT_BEAM_M * 65536u) {
                continue; /* behind the headlights too */
            }
            s = along(l->side, v->x, v->y, v->z);
            s = (s < 0 ? -s : s) + (VRX_ONE >> 2);
            if (s >= VRX_NIGHT_BEAM_COLS * (VRX_ONE >> 1)) {
                continue;
            }
            light = vrx_night_beam[(f + (VRX_ONE >> 2)) >> 15][s >> 15];
        }
        if (light != 0) {
            fx32 h = mul2(v->y, g_up_y, v->z, g_up_z) + l->height -
                     fx32_mul(f, l->slope);

            sum += height_fade(light, h) * l->gain >> 8;
        }
    }
    return sum >= VRX_NIGHT_FULL ? VRX_NIGHT_LEVELS - 1
                                 : (unsigned)sum * VRX_NIGHT_LEVELS >> 8;
}

int vrx_night_near(fx32 x, fx32 y, fx32 z)
{
    int i;

    for (i = 0; i < g_view_count; i++) {
        const view_light *l = &g_view_light[i];
        fx32 f = along(l->ahead, x, y, z), s = along(l->side, x, y, z);
        fx32 h;

        s = s < 0 ? -s : s;
        if (l->lamp ? (f < 0 ? -f : f) + s > 20 * VRX_ONE
                    : f < -2 * VRX_ONE || f > 34 * VRX_ONE ||
                          s > 6 * VRX_ONE + f / 3) {
            continue;
        }
        h = mul2(y, g_up_y, z, g_up_z) + l->height - fx32_mul(f, l->slope);
        if (h > -VRX_NIGHT_BELOW_M && h < VRX_NIGHT_LOW_M + VRX_NIGHT_FADE_M) {
            return 1;
        }
    }
    return 0;
}

void vrx_night_stars_add(vrx_quad_list *list, const vrx_view *view)
{
    int i, k;

    if (!vrx_night_on || view->steep) {
        return;
    }
    for (i = 0; i < VRX_NIGHT_STARS; i++) {
        const fx32 *d = g_star[i];
        fx32 ahead = mul2(d[0], view->sin_yaw, d[2], view->cos_yaw);
        vrx_view_vertex v;
        vrx_quad *q;

        if (ahead < VRX_ONE / 4 || list->count >= list->capacity) {
            continue;
        }
        v.x = mul2(d[0], view->zoom_cos_yaw, d[2], -view->zoom_sin_yaw);
        v.y = mul2(d[1], view->zoom_cos_pitch, ahead, -view->zoom_sin_pitch);
        v.z = mul2(d[1], view->sin_pitch, ahead, view->cos_pitch);
        v.x *= 64; /* a direction: any distance beyond the near plane */
        v.y *= 64;
        v.z *= 64;
        vrx_view_project(&v);
        if (v.code != 0) {
            continue;
        }
        q = &list->quads[list->count++];
        for (k = 0; k < 4; k++) {
            q->v[k][0] = v.sx;
            q->v[k][1] = v.sy;
        }
        q->color = VRX_COLOR_STAR;
        q->light = 0;
    }
}

/* ---- Colours --------------------------------------------------------------- */

int vrx_night_glows(vrx_color color)
{
    return color == VRX_COLOR_TAIL_LIGHT || color == VRX_COLOR_HEAD_LIGHT ||
           color >= VRX_COLOR_LAMP || color == VRX_COLOR_MENU_YELLOW;
}

void vrx_night_rgb(uint16_t word, unsigned light, uint8_t out[3])
{
    int i;

    if (vrx_night_glows(VRX_COLOR_BASE(word))) {
        vrx_color_word_rgb((uint16_t)VRX_COLOR_BASE(word), out);
        return;
    }
    vrx_color_word_rgb(word, out);
    for (i = 0; i < 3; i++) {
        int k = vrx_night_dark[i] +
                vrx_night_add[i] * (int)light / VRX_NIGHT_FULL;
        int c = out[i] * k >> 8;

        out[i] = (uint8_t)(c > 255 ? 255 : c);
    }
}
