/* Falling rain (D-RAIN-5). See vrx_rain.h. */

#include "graphics/vrx_rain.h"

#include <string.h>

#include "world/vrx_weather.h"

#define FALL_SLOW 13              /* pixels a tick, standing */
#define FALL_FAST 6               /* more at FAST */
#define FAST      ((fx32)(40 * 65536)) /* m/s */
#define CUT       2048            /* turn units a tick (11 degrees): not a
                                   * turn but another camera */

/* How the light of the groups changes: of 15 groups `lit` shine at a time. */
static const struct {
    uint8_t lit, level;
} g_strength[VRX_WEATHER_COUNT] = { { 0, 0 }, { 6, 64 }, { 11, 88 } };

static const int16_t g_light[VRX_WEATHER_COUNT][3] = {
    { 0, 0, 0 }, { -16, -13, -8 }, { -36, -33, -28 }
};

void vrx_rain_streaks(vrx_rain_streak out[VRX_RAIN_STREAKS])
{
    uint32_t seed = 1998;
    int i;

    for (i = 0; i < VRX_RAIN_STREAKS; i++) {
        seed = seed * 1664525u + 1013904223u;
        /* One in each of 12 x 8 boxes: no holes and no heaps. */
        out[i].x = (uint8_t)((i % 12) * 21 + (seed >> 24) % 21u);
        out[i].y = (uint8_t)((i / 12) * 16 + (seed >> 19 & 15u));
        out[i].length = (uint8_t)(10 + (seed >> 14 & 31u) % 13u);
        out[i].group = (uint8_t)(1 + (i * 7 + i / 12) % VRX_RAIN_GROUPS);
    }
}

int vrx_rain_shift(int lean, int down)
{
    return lean < 0 ? -(-lean * down / 4) : lean * down / 4;
}

void vrx_rain_reset(vrx_rain *r)
{
    memset(r, 0, sizeof *r);
}

fx32 vrx_rain_speed(const fx32 velocity[3])
{
    fx32 x = velocity[0] < 0 ? -velocity[0] : velocity[0];
    fx32 z = velocity[2] < 0 ? -velocity[2] : velocity[2];

    return x > z ? x + z / 2 : z + x / 2; /* within 12 % of the length */
}

void vrx_rain_update(vrx_rain *r, uint32_t ticks, fx_turn heading, fx32 speed)
{
    fx32 turn = 0;
    int fall, want;

    if (ticks == 0) {
        return;
    }
    ticks = ticks > 8 ? 8 : ticks;
    if (r->valid) {
        turn = (int16_t)(fx_turn)(heading - r->heading) / (fx32)ticks;
        if (turn > CUT || turn < -CUT) {
            turn = 0;
            r->turning = 0;
        }
    }
    r->heading = heading;
    r->valid = 1;
    r->turning += (turn * 256 - r->turning) / 4; /* turn in 1/256 */

    speed = speed < 0 ? -speed : speed;
    speed = speed > FAST ? FAST : speed;
    fall = FALL_SLOW + (int)((int64_t)FALL_FAST * speed / FAST);

    /* A turn of 75 units a tick (25 degrees a second) moves the picture 2
     * pixels a tick to the side: a bit under a quarter of the fall. */
    want = -r->turning / (75 * 256 / 2); /* in halves of a lean */
    if (want >= 2 * r->lean + 2 || want <= 2 * r->lean - 2 || want == 0) {
        want = want < 0 ? -((1 - want) / 2) : (want + 1) / 2;
        r->lean = want > VRX_RAIN_LEANS    ? VRX_RAIN_LEANS
                  : want < -VRX_RAIN_LEANS ? -VRX_RAIN_LEANS
                                           : want;
    }
    fall *= (int)ticks;
    r->y = (r->y + fall) % VRX_RAIN_H;
    r->x = (r->x + vrx_rain_shift(r->lean, fall) + VRX_RAIN_W) % VRX_RAIN_W;
    r->step++;
}

void vrx_rain_color(const vrx_rain *r, int weather, int group, uint8_t out[3])
{
    int level = 0;

    if (weather > VRX_WEATHER_DRY && weather < VRX_WEATHER_COUNT &&
        group >= 1 && group <= VRX_RAIN_GROUPS &&
        (r->step * 4u + (unsigned)group * 11u) % VRX_RAIN_GROUPS <
            g_strength[weather].lit) {
        level = g_strength[weather].level - group % 3 * 16;
    }
    out[0] = (uint8_t)(level * 13 / 16);
    out[1] = (uint8_t)(level * 15 / 16);
    out[2] = (uint8_t)level;
}

void vrx_rain_light(int weather, int16_t out[3])
{
    memcpy(out, g_light[weather > 0 && weather < VRX_WEATHER_COUNT ? weather
                                                                   : 0],
           sizeof g_light[0]);
}

static uint8_t added(int a, int b)
{
    a += b;
    return (uint8_t)(a < 0 ? 0 : a > 255 ? 255 : a);
}

void vrx_rain_draw(uint8_t *fb, int width, int height, const vrx_rain *r,
                   int weather)
{
    vrx_rain_streak streak[VRX_RAIN_STREAKS];
    int size = height / 240 < 1 ? 1 : height / 240; /* of a sheet pixel */
    int w = width / size, h = height / size;
    int16_t light[3];
    uint8_t table[3][256];
    int i, k, n, row, x0, y0;

    if (weather <= VRX_WEATHER_DRY || weather >= VRX_WEATHER_COUNT) {
        return;
    }
    vrx_rain_light(weather, light);
    for (k = 0; k < 3; k++) {
        for (i = 0; i < 256; i++) {
            table[k][i] = added(i, light[k]);
        }
    }
    n = width * height;
    for (i = 0; i < n; i++) {
        for (k = 0; k < 3; k++) {
            fb[3 * i + k] = table[k][fb[3 * i + k]];
        }
    }
    vrx_rain_streaks(streak);
    for (i = 0; i < VRX_RAIN_STREAKS; i++) {
        uint8_t c[3];

        vrx_rain_color(r, weather, streak[i].group, c);
        if (c[2] == 0) {
            continue;
        }
        for (y0 = (streak[i].y + r->y) % VRX_RAIN_H - VRX_RAIN_H; y0 < h;
             y0 += VRX_RAIN_H) {
            for (x0 = (streak[i].x + r->x) % VRX_RAIN_W - VRX_RAIN_W; x0 < w;
                 x0 += VRX_RAIN_W) {
                for (row = 0; row < streak[i].length * size; row++) {
                    int x = (x0 + vrx_rain_shift(r->lean, row / size)) * size;
                    int y = y0 * size + row;
                    uint8_t *p;

                    if (x < 0 || y < 0 || x + size > width || y >= height) {
                        continue;
                    }
                    p = fb + 3 * (y * width + x);
                    for (n = 0; n < 3 * size; n++) {
                        p[n] = added(p[n], c[n % 3]);
                    }
                }
            }
        }
    }
}
