/* Night light per pixel (D-NGT-2). See vrx_night_pixels.h. */

#include "graphics/vrx_night_pixels.h"

#include <math.h>
#include <string.h>

#include "graphics/vrx_night.h"
#include "graphics/vrx_palette.h"

/* A light along the pixels of the picture: the pixel (rx, ry) at distance z
 * is z * (ahead[0] rx + ahead[1] ry + ahead[2]) + ahead[3] m along the beam,
 * and so on to the side and up. */
typedef struct pixel_light {
    float ahead[4], side[4], up[3], height; /* up has no rx */
    float z0, z1; /* it reaches nothing nearer or further than this */
    float slope, gain;
    int lamp;
} pixel_light;

/* Light 0..255 of a beam, between the entries of the table. */
static float beam_at(float f, float s)
{
    int i, k;
    float a, b, top, low;

    s = fabsf(s) * 2.0f;
    f *= 2.0f;
    if (f < 0.0f || f >= VRX_NIGHT_BEAM_ROWS - 1 ||
        s >= VRX_NIGHT_BEAM_COLS - 1) {
        return 0.0f;
    }
    i = (int)f;
    k = (int)s;
    a = f - (float)i;
    b = s - (float)k;
    low = vrx_night_beam[i][k] +
          b * (float)(vrx_night_beam[i][k + 1] - vrx_night_beam[i][k]);
    top = vrx_night_beam[i + 1][k] +
          b * (float)(vrx_night_beam[i + 1][k + 1] - vrx_night_beam[i + 1][k]);
    return low + a * (top - low);
}

static float pool_at(float f, float s)
{
    float q = (f * f + s * s) * VRX_NIGHT_LAMP_STEPS /
              (VRX_NIGHT_LAMP_M * VRX_NIGHT_LAMP_M);
    int i;

    if (q >= VRX_NIGHT_LAMP_STEPS) {
        return 0.0f;
    }
    i = (int)q;
    return vrx_night_pool[i] +
           (q - (float)i) * (float)(vrx_night_pool[i + 1] - vrx_night_pool[i]);
}

/* The ground direction (dx, dz) seen from the pixels. */
static void axis_set(float out[4], const vrx_night_camera *c,
                     const vrx_night_light *l, float dx, float dz)
{
    float ahead = dx * c->sin_yaw + dz * c->cos_yaw;

    out[0] = (dx * c->cos_yaw - dz * c->sin_yaw) / c->zoom;
    out[1] = -ahead * c->sin_pitch / c->zoom;
    out[2] = ahead * c->cos_pitch;
    out[3] = (c->pos[0] - fx32_to_float(l->pos[0])) * dx +
             (c->pos[2] - fx32_to_float(l->pos[2])) * dz;
}

static void light_set(pixel_light *p, const vrx_night_camera *c,
                      const vrx_night_light *l)
{
    float dx = fx32_to_float(l->dir_x), dz = fx32_to_float(l->dir_z);
    float mid, reach, z;

    p->lamp = l->dir_x == 0 && l->dir_z == 0;
    p->gain = (float)l->gain / 256.0f;
    p->slope = fx32_to_float(l->slope);
    if (p->lamp) {
        dz = 1.0f;
    }
    axis_set(p->ahead, c, l, dx, dz);
    axis_set(p->side, c, l, dz, -dx);
    p->up[0] = 0.0f;
    p->up[1] = c->cos_pitch / c->zoom;
    p->up[2] = c->sin_pitch;
    p->height = c->pos[1] - fx32_to_float(l->pos[1]);
    /* A ball round everything it lights. */
    mid = p->lamp ? 0.0f : 0.5f * VRX_NIGHT_BEAM_M;
    reach = p->lamp ? VRX_NIGHT_LAMP_M + 5.0f : 0.5f * VRX_NIGHT_BEAM_M + 9.0f;
    z = ((fx32_to_float(l->pos[0]) + dx * mid - c->pos[0]) * c->sin_yaw +
         (fx32_to_float(l->pos[2]) + dz * mid - c->pos[2]) * c->cos_yaw) *
            c->cos_pitch - p->height * c->sin_pitch;
    p->z0 = z - reach;
    p->z1 = z + reach;
}

/* Light 0..255 at a point. */
static float light_at(const pixel_light *p, int n, float rx, float ry,
                      float z)
{
    const float low = fx32_to_float(VRX_NIGHT_LOW_M);
    const float fade = fx32_to_float(VRX_NIGHT_FADE_M);
    const float below = fx32_to_float(VRX_NIGHT_BELOW_M);
    float sum = 0.0f;
    int i;

    for (i = 0; i < n; i++, p++) {
        float f, s, h, light;

        if (z < p->z0 || z > p->z1) {
            continue;
        }
        f = z * (p->ahead[0] * rx + p->ahead[1] * ry + p->ahead[2]) +
            p->ahead[3];
        s = z * (p->side[0] * rx + p->side[1] * ry + p->side[2]) + p->side[3];
        light = p->lamp ? pool_at(f, s) : beam_at(f, s);
        if (light <= 0.0f) {
            continue;
        }
        h = z * (p->up[1] * ry + p->up[2]) + p->height - f * p->slope;
        if (h > low) {
            light *= h < low + fade ? 1.0f - (h - low) / fade : 0.0f;
        } else if (h < -below) {
            light = 0.0f;
        }
        sum += light * p->gain;
    }
    return sum;
}

static void stars(uint8_t *fb, const uint16_t *depth, int width, int height,
                  int horizon, const vrx_night_camera *c)
{
    const fx32 (*star)[3] = vrx_night_stars();
    float focal = (float)width * 0.5f;
    int i;

    for (i = 0; i < VRX_NIGHT_STARS; i++) {
        float dx = fx32_to_float(star[i][0]), dy = fx32_to_float(star[i][1]);
        float dz = fx32_to_float(star[i][2]);
        float ahead = dx * c->sin_yaw + dz * c->cos_yaw;
        float z = dy * c->sin_pitch + ahead * c->cos_pitch;
        float x, y;
        int px, py;

        if (z < 0.1f) {
            continue;
        }
        x = (dx * c->cos_yaw - dz * c->sin_yaw) * c->zoom / z;
        y = (dy * c->cos_pitch - ahead * c->sin_pitch) * c->zoom / z;
        if (fabsf(x) >= 1.0f || fabsf(y) >= 1.0f) {
            continue;
        }
        px = (int)((float)width * 0.5f + x * focal);
        py = (int)((float)height * 0.5f - y * focal);
        if (px < 0 || px + 1 >= width || py < 0 || py >= horizon) {
            continue;
        }
        /* One star in four is two pixels wide. */
        for (; px < width; px++) {
            if (depth[py * width + px] == 0) {
                memcpy(&fb[(py * width + px) * 3],
                       vrx_palette[VRX_COLOR_STAR], 3);
            }
            if (i % 4 != 0 || (px & 1)) {
                break;
            }
        }
    }
}

void vrx_night_pixels(uint8_t *fb, const uint16_t *depth, int width, int height,
                      const vrx_night_camera *c)
{
    static uint16_t scale[VRX_NIGHT_FULL + 1][3]; /* 1/256 of the colour */
    pixel_light light[VRX_NIGHT_MAX_LIGHTS];
    const vrx_night_light *l;
    int n = vrx_night_lights(&l), i, k, x, y, horizon = height;
    float floor_light = (float)vrx_night_floor();
    float step = 2.0f / (float)width;

    for (i = 0; i < n; i++) {
        light_set(&light[i], c, &l[i]);
    }
    for (i = 0; i <= VRX_NIGHT_FULL; i++) {
        for (k = 0; k < 3; k++) {
            scale[i][k] = (uint16_t)(vrx_night_dark[k] +
                                     vrx_night_add[k] * i / VRX_NIGHT_FULL);
        }
    }
    for (y = 0; y < height; y++) {
        const uint16_t *d = &depth[y * width];
        uint8_t *p = &fb[y * width * 3];
        float ry = ((float)height * 0.5f - (float)y) * step;
        float down = ry * c->cos_pitch / c->zoom + c->sin_pitch;
        /* The ground plane, where nothing was drawn. */
        float ground = down < -1e-4f ? (c->ground - c->pos[1]) / down : 0.0f;

        if (horizon == height && (ground > 0.0f ||
                                  down * c->zoom <= step * c->cos_pitch)) {
            horizon = y;
        }
        if (y >= horizon && ground <= 0.0f) {
            ground = 1e6f; /* the row of the horizon itself */
        }
        for (x = 0; x < width; x++, p += 3) {
            float z = d[x] == 0 ? ground : VRX_NIGHT_NEAR / (float)d[x];
            float sum;
            const uint16_t *s;

            if (z <= 0.0f || d[x] == VRX_NIGHT_GLOW) {
                continue; /* the sky, or something that glows */
            }
            sum = floor_light +
                  light_at(light, n, (float)(x - width / 2) * step, ry, z);
            s = scale[sum >= VRX_NIGHT_FULL ? VRX_NIGHT_FULL : (int)sum];
            for (k = 0; k < 3; k++) {
                int v = p[k] * s[k] >> 8;

                p[k] = (uint8_t)(v > 255 ? 255 : v);
            }
        }
    }
    stars(fb, depth, width, height, horizon, c);
}
