/* Blob shadows (D-SHD-1). See vrx_shadow.h. */

#include "graphics/vrx_shadow.h"

#include "graphics/vrx_car_models.h"
#include "graphics/vrx_night.h"
#include "math/fx_trig.h"
#include "world/vrx_track.h"
#include "world/vrx_weather.h"

#define CM(x) ((fx32)((x) * 65536 / 100))

/* Beyond the wheels, at the side and at the front and back: the outer sixth
 * of the size is soft, so that much has to show round the body (D-SHD-3; was
 * 40, 110 and 65). */
#define SIDE_M CM(24)
#define END_M  CM(92)
#define END_BUGGY_M CM(55) /* its wheels are at its ends */

fx32 vrx_shadow_strength(void)
{
    return vrx_night_on                              ? VRX_SHADOW_NIGHT
           : vrx_weather_get() != VRX_WEATHER_DRY ? VRX_SHADOW_RAIN
                                                     : VRX_SHADOW_DAY;
}

void vrx_shadow_car(vrx_shadow *out, const vrx_render_scene *car, int segment)
{
    vrx_car_wheel_geom front, rear;
    vrx_track_ground ground;
    fx32 middle, high;

    vrx_car_model_wheel(car->car_model, 0, &front);
    vrx_car_model_wheel(car->car_model, 2, &rear);
    (void)vrx_track_ground_at(car->car_position, segment, &ground);

    high = car->car_position[1] - ground.height -
           vrx_car_model_get(car->car_model)->cg_height;
    high = high < 0                   ? 0
           : high > VRX_SHADOW_HIGH_M ? VRX_SHADOW_HIGH_M
                                      : high;
    high = fx32_div(high, VRX_SHADOW_HIGH_M); /* 0..1 */

    /* Half as large and a quarter as dark at the top. */
    out->half_width = (front.mount.x < 0 ? -front.mount.x : front.mount.x) +
                      front.half_width + SIDE_M;
    out->half_length = (front.mount.z - rear.mount.z) / 2 + front.radius +
                       (car->car_model == VRX_CAR_BUGGY ? END_BUGGY_M : END_M);
    out->half_width -= fx32_mul(out->half_width, high) / 2;
    out->half_length -= fx32_mul(out->half_length, high) / 2;
    out->strength = vrx_shadow_strength();
    out->strength -= fx32_mul(out->strength, high) / 4 * 3;

    out->sin_yaw = fx_sin(car->car_yaw);
    out->cos_yaw = fx_cos(car->car_yaw);
    middle = (front.mount.z + rear.mount.z) / 2;
    out->center[0] = car->car_position[0] + fx32_mul(middle, out->sin_yaw);
    out->center[2] = car->car_position[2] + fx32_mul(middle, out->cos_yaw);
    out->slope[0] = ground.slope[0];
    out->slope[1] = ground.slope[1];
    out->center[1] = ground.height +
                     fx32_mul(middle, fx32_mul(out->slope[0], out->sin_yaw) +
                                          fx32_mul(out->slope[1],
                                                   out->cos_yaw));
}

fx32 vrx_shadow_height(const vrx_shadow *s, fx32 x, fx32 z)
{
    return s->center[1] + fx32_mul(x - s->center[0], s->slope[0]) +
           fx32_mul(z - s->center[2], s->slope[1]);
}

void vrx_shadow_corners(const vrx_shadow *s, fx32 out[VRX_SHADOW_CORNERS][3])
{
    /* Of the half width and length, tenths; clockwise from above. */
    static const int8_t at[VRX_SHADOW_CORNERS][2] = {
        { -7, 10 }, { 7, 10 },   { 10, 7 },   { 10, -7 },
        { 7, -10 }, { -7, -10 }, { -10, -7 }, { -10, 7 }
    };
    int i;

    for (i = 0; i < VRX_SHADOW_CORNERS; i++) {
        fx32 side = s->half_width / 10 * at[i][0];
        fx32 ahead = s->half_length / 10 * at[i][1];

        out[i][0] = s->center[0] + fx32_mul(side, s->cos_yaw) +
                    fx32_mul(ahead, s->sin_yaw);
        out[i][2] = s->center[2] - fx32_mul(side, s->sin_yaw) +
                    fx32_mul(ahead, s->cos_yaw);
        out[i][1] = vrx_shadow_height(s, out[i][0], out[i][2]);
    }
}
