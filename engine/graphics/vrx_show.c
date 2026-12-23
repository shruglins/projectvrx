/* Presentation: demo driver and podium (D-SHOW-1..3). See vrx_show.h. */

#include "graphics/vrx_show.h"

#include <string.h>

#include "ai/vrx_line.h"
#include "career/vrx_career.h"
#include "graphics/vrx_menu_build.h"
#include "graphics/vrx_palette.h"
#include "math/fx_trig.h"
#include "math/fx_vec3.h"
#include "physics/vrx_car_params.h"
#include "world/vrx_circuits.h"

#define DEMO_LAPS   99
#define DEMO_STEER  2048                /* turn units, as the keyboard's */
#define DEMO_PACE   ((fx32)55705)       /* 0.85 of the line's speed */
#define DEMO_SLACK  ((fx32)65536)       /* m/s over it before braking */
#define DEMO_AHEAD  ((fx32)(6 * 65536)) /* m looked ahead, and 0.4 s more */
#define DEMO_TIME   ((fx32)26214)

int vrx_show_idle(uint32_t *frames, int any_key)
{
    if (any_key) {
        *frames = 0;
        return 0;
    }
    if (++*frames < VRX_SHOW_IDLE_FRAMES) {
        return 0;
    }
    *frames = 0;
    return 1;
}

void vrx_show_race_start(vrx_race *race, int circuit, int turn)
{
    uint8_t cars[VRX_RACE_MAX_CARS];

    vrx_circuit_race_cars(circuit, turn % VRX_CAR_PARAMS_BUGGY,
                          VRX_RACE_MAX_CARS, cars);
    vrx_race_start_cars(race, VRX_RACE_MAX_CARS, VRX_RACE_MAX_CARS - 1,
                        DEMO_LAPS, cars);
}

void vrx_show_drive(const vrx_race *race, vrx_sim_input *out)
{
    const vrx_vehicle_state *v = &race->player.vehicle;
    fx_vec3 vel = { v->velocity[0], VRX_ZERO, v->velocity[2] };
    fx32 speed = fx_vec3_len(vel), length = vrx_line_segment_length();
    fx32 aim[2], want;
    int32_t err;
    int seg = race->player.track_hint;

    out->throttle = out->brake = out->steering = VRX_ZERO;
    if (length <= 0) {
        return;
    }
    vrx_line_point(seg + (int)(fx32_div(DEMO_AHEAD +
                                            fx32_mul(speed, DEMO_TIME),
                                        length) >> 16),
                   VRX_ZERO, aim);
    err = (int16_t)(uint16_t)(fx_atan2(fx32_sub(aim[0], v->position[0]),
                                       fx32_sub(aim[1], v->position[2])) -
                              v->rotation[0]);
    out->steering = (fx32)(err > DEMO_STEER    ? DEMO_STEER
                           : err < -DEMO_STEER ? -DEMO_STEER
                                               : err);
    want = fx32_mul(vrx_line_speed(VRX_LINE_RACING, seg), DEMO_PACE);
    if (speed < want) {
        out->throttle = VRX_ONE;
    } else if (speed > want + DEMO_SLACK) {
        out->brake = VRX_ONE;
    }
}

/* ---- Podium -------------------------------------------------------------- */

void vrx_show_podium_init(vrx_show_podium *p, const vrx_race *race)
{
    int i;

    memset(p, 0, sizeof *p);
    for (i = 0; i < VRX_SHOW_STEPS; i++) {
        p->car[i] = VRX_SHOW_NOBODY;
        if (i < race->car_count) {
            p->car[i] = race->order[i];
            p->model[i] = vrx_race_body(race, race->order[i])->car;
        }
    }
    p->place = race->position[0];
}

static const char *place_text(vrx_show_podium *p)
{
    static const char *const end[] = { "TH", "ST", "ND", "RD" };

    strcpy(p->text, "YOU FINISHED ");
    p->text[13] = (char)('0' + p->place % 10);
    strcpy(p->text + 14, end[p->place <= 3 ? p->place : 0]);
    return p->text;
}

int vrx_show_podium_layout(vrx_show_podium *p, int w, int h,
                           vrx_menu_draw *out)
{
    static const char *const number[VRX_SHOW_STEPS] = { "1", "2", "3" };
    static const int column[VRX_SHOW_STEPS] = { 0, -1, 1 };
    static const int height[VRX_SHOW_STEPS] = { 30, 21, 14 }; /* % of h */
    vrx_menu_builder b = { out, 0 };
    int u = h / 240 < 1 ? 1 : h / 240;
    int step = w * 27 / 100, floor = h * 85 / 100, i;
    uint32_t up = VRX_SHOW_STEPS * VRX_SHOW_STEP_FRAMES;

    vrx_menu_add(&b, VRX_MENU_FILL, VRX_COLOR_MENU_BG, 0, 0, w, h);
    vrx_menu_add(&b, VRX_MENU_FILL, VRX_COLOR_MENU_BLACK, 0, floor, w,
                 h - floor);
    for (i = VRX_SHOW_STEPS - 1; i >= 0; i--) {
        uint32_t from = (uint32_t)(VRX_SHOW_STEPS - 1 - i) *
                        VRX_SHOW_STEP_FRAMES;
        uint32_t t = p->frames > from ? p->frames - from : 0;
        int cx = w / 2 + column[i] * (step + 2 * u);
        int top, full = h * height[i] / 100;
        int color = p->car[i] == 0 ? VRX_COLOR_MENU_YELLOW
                                   : VRX_COLOR_MENU_TEXT;
        vrx_menu_draw *d;

        if (p->car[i] == VRX_SHOW_NOBODY || t == 0) {
            continue;
        }
        t = t > VRX_SHOW_STEP_FRAMES ? VRX_SHOW_STEP_FRAMES : t;
        top = floor - full * (int)t / (int)VRX_SHOW_STEP_FRAMES;
        vrx_menu_add(&b, VRX_MENU_FILL, VRX_COLOR_MENU_PANEL, cx - step / 2,
                     top, step, floor - top);
        vrx_menu_add(&b, VRX_MENU_FILL, color, cx - step / 2, top, step,
                     2 * u);
        /* The wheels stand 3/4 down the car's square. */
        d = vrx_menu_add(&b, VRX_MENU_CAR_VIEW, VRX_COLOR_CAR, cx - step / 2,
                         top - step * 3 / 4, step, step);
        if (d != NULL) {
            d->id = p->model[i];
            d->yaw = (fx_turn)(VRX_MENU_CAR_YAW +
                               (i == 0 ? p->frames * VRX_MENU_CAR_SPIN : 0));
        }
        if (t == VRX_SHOW_STEP_FRAMES) {
            vrx_menu_text(&b, cx, top + 6 * u, 2 * u, color,
                          vrx_career_driver(p->car[i]));
            vrx_menu_text(&b, cx, floor - 9 * u, u, VRX_COLOR_MENU_DIM,
                          number[i]);
        }
    }
    if (p->frames >= up) {
        vrx_menu_text(&b, w / 2, h * 6 / 100, 3 * u, VRX_COLOR_MENU_YELLOW,
                      p->car[0] == 0 ? "YOU WIN!" : "WINNER");
        vrx_menu_text(&b, w / 2, h * 6 / 100 + 26 * u, 2 * u,
                      VRX_COLOR_MENU_TEXT,
                      p->car[0] == 0 ? "FIRST PLACE"
                                     : vrx_career_driver(p->car[0]));
        if (p->car[0] != 0) {
            vrx_menu_text(&b, w / 2, floor + 5 * u, 2 * u,
                          VRX_COLOR_MENU_YELLOW, place_text(p));
        }
    }
    vrx_menu_text(&b, w / 2, h - 11 * u, u, VRX_COLOR_MENU_DIM,
                  "A / ENTER: CONTINUE");
    return b.count;
}
