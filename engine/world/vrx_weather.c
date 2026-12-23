/* Weather (D-RAIN-1, D-RAIN-2). See vrx_weather.h. */

#include "world/vrx_weather.h"

#include "world/vrx_track.h"

static int g_weather;

/* Q16.16; the dry column is vrx_surface_friction. The road loses about a
 * third in rain, loose ground less than that. */
static const fx32 g_wet[VRX_WEATHER_COUNT - 1][VRX_SURFACE_COUNT] = {
    {
        45875, /* asphalt      0.70 */
        45875, /* wet asphalt  0.70, wet already */
        19661, /* grass        0.30 */
        32768, /* gravel       0.50 */
        32768, /* kerbs        0.50 */
        36045, /* dirt         0.55 */
        24904  /* mud          0.38 */
    },
    {
        38011, /* asphalt      0.58 */
        38011, /* wet asphalt  0.58 */
        16384, /* grass        0.25 */
        29491, /* gravel       0.45 */
        27525, /* kerbs        0.42 */
        30802, /* dirt         0.47 */
        20972  /* mud          0.32 */
    }
};

void vrx_weather_set(int weather)
{
    g_weather = weather > VRX_WEATHER_DRY && weather < VRX_WEATHER_COUNT
                    ? weather
                    : VRX_WEATHER_DRY;
}

int vrx_weather_get(void)
{
    return g_weather;
}

const char *vrx_weather_name(int weather)
{
    return weather == VRX_WEATHER_RAIN    ? "RAIN"
           : weather == VRX_WEATHER_HEAVY ? "HEAVY RAIN"
                                          : "DRY";
}

fx32 vrx_weather_grip(unsigned surface)
{
    if (surface >= VRX_SURFACE_COUNT) {
        surface = VRX_SURFACE_GRASS;
    }
    return g_weather == VRX_WEATHER_DRY ? vrx_surface_friction[surface]
                                        : g_wet[g_weather - 1][surface];
}
