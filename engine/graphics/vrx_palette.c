/* World colours (D-S3-18/27/47). See vrx_palette.h. */

#include "graphics/vrx_palette.h"

#include "world/vrx_weather.h"

const uint8_t vrx_palette[VRX_COLOR_COUNT][3] = {
    {  90,  90,  90 }, /* dry asphalt */
    {  55,  55,  62 }, /* wet asphalt */
    {  70, 120,  55 }, /* grass */
    { 140, 115,  70 }, /* gravel */
    { 190,  70,  60 }, /* kerbs */
    { 235, 235, 235 }, /* start line */
    { 200,   0,   0 }, /* car body and nose */
    {  40,  40,  45 }, /* tyre */
    { 205,  75,  65 }, /* barrier, red panel */
    { 225, 225, 225 }, /* barrier, white panel */
    { 105,  75,  50 }, /* trunk */
    {  60, 135,  60 }, /* crown, lit faces */
    {  55, 110,  55 }, /* crown, shaded faces */
    { 120, 125, 135 }, /* gantry legs */
    { 240, 190,  60 }, /* gantry beam */
    { 135, 180, 225 }, /* sky */
    {   0,  90,   0 }, /* ground */
    {  30,  80, 200 }, /* opponent 1, blue */
    { 245, 215,   0 }, /* opponent 2, yellow */
    { 240, 130,  20 }, /* opponent 3, orange */
    { 130,  60, 170 }, /* opponent 4, purple */
    {   0, 150, 150 }, /* opponent 5, teal */
    { 150, 110,  75 }, /* dirt road */
    { 110,  85,  55 }, /* embankment sides */
    { 160, 160, 150 }, /* tunnel walls */
    {  45,  60,  80 }, /* car glass */
    {  28,  28,  30 }, /* car trim */
    { 190,  25,  30 }, /* tail lights */
    { 235, 230, 200 }, /* head lights */
    {  24,  34,  58 }, /* menu background */
    {  52,  66,  96 }, /* menu square inside */
    {   6,   6,   8 }, /* menu square, not selected (near black: pure
                        * black is "nothing drawn" in the tests) */
    { 255, 214,   0 }, /* menu selection */
    { 240, 240, 240 }, /* menu text */
    { 110, 118, 135 }, /* menu text, not available */
    { 232, 232, 220 }, /* menu circuit line */
    { 230, 230, 225 }, /* road lines */
    {  58,  58,  60 }, /* skid marks */
    { 112, 112, 110 }, /* patch, lighter */
    {  70,  70,  73 }, /* patch, darker */
    {  85,  62,  42 }, /* mud road */
    { 118,  86,  56 }, /* ruts in dirt */
    {  58,  41,  27 }, /* ruts in mud */
    { 182, 145, 102 }, /* dirt, packed tops */
    { 172, 152, 112 }, /* gravel, loose stones */
    { 255,  70,  50 }, /* brake lights */
    { 214,  96,  40 }, /* autumn leaves, orange */
    { 196,  58,  42 }, /* autumn leaves, red */
    { 228, 164,  52 }, /* autumn leaves, gold */
    { 150, 128,  52 }, /* autumn leaves, olive */
    { 222, 122,  44 }, /* autumn leaves, copper */
    { 171,  76,  32 }, /* the same, dark side */
    { 156,  46,  33 }, /* the same, dark side */
    { 182, 131,  41 }, /* the same, dark side */
    { 120, 102,  41 }, /* the same, dark side */
    { 177,  97,  35 }, /* the same, dark side */
    /* large scenery, tools/gen_props.py */
    { 150, 150, 145 }, /* wall */
    {  70,  80, 100 }, /* roof */
    { 224, 226, 226 }, /* fascia */
    { 110, 115, 125 }, /* steel */
    { 190,  55,  50 }, /* seat r */
    {  45,  85, 170 }, /* seat b */
    { 225, 185,  60 }, /* seat y */
    { 215, 215, 210 }, /* seat w */
    { 255, 250, 215 }, /* lamp */
    {  30,  32,  40 }, /* board */
    { 236, 188,  64 }, /* board t */
    { 150, 138, 120 }, /* rock */
    { 128, 118, 106 }, /* rockdark */
    {  98, 122,  72 }, /* moss */
    {  70, 112,  62 }, /* hill */
    { 140, 134, 128 }, /* peak */
    {  74,  68,  62 }, /* dark */
    { 228, 214, 184 }, /* cream */
    { 160,  84,  66 }, /* brick */
    { 228, 228, 222 }, /* white */
    { 132, 158, 180 }, /* blue */
    {  84,  88,  98 }, /* slate */
    { 150,  70,  50 }, /* tile */
    { 112,  76,  52 }, /* brown */
    { 150,  42,  36 }, /* barn */
    {  58,  76,  98 }, /* glass */
    {  84,  54,  38 }, /* door */
    { 172, 178, 184 }, /* metal */
    {  74, 110,  86 }, /* green */
    { 196,  62,  52 }, /* awn r */
    {  70, 120,  90 }, /* awn g */
    { 222, 170,  70 }, /* awn y */
    { 255, 222, 150 }, /* street lamp */
    { 150, 155, 180 }, /* star */
    {   8,  10,  32 }  /* night sky */
};

/* What water changes. Everything else keeps its dry colour. */
static const struct {
    uint8_t color, rgb[3];
} g_wet[] = {
    { VRX_COLOR_ROAD,         {  58,  66,  82 } },
    { VRX_COLOR_ROAD + 1,     {  52,  60,  76 } }, /* wet in the dry too */
    { VRX_COLOR_ROAD + 2,     {  50,  92,  48 } }, /* grass */
    { VRX_COLOR_ROAD + 3,     { 104,  88,  62 } }, /* gravel */
    { VRX_COLOR_ROAD + 4,     { 160,  56,  52 } }, /* kerbs */
    { VRX_COLOR_DIRT,         { 106,  78,  56 } },
    { VRX_COLOR_EARTH,        {  84,  66,  46 } },
    { VRX_COLOR_MUD,          {  62,  47,  36 } },
    { VRX_COLOR_SKY,          { 150, 158, 170 } },
    { VRX_COLOR_GROUND,       {   0,  72,  10 } },
    { VRX_COLOR_ROAD_LINE,    { 204, 210, 218 } },
    { VRX_COLOR_SKID,         {  40,  46,  58 } },
    { VRX_COLOR_PATCH_LIGHT,  {  74,  82,  98 } },
    { VRX_COLOR_PATCH_DARK,   {  46,  53,  67 } },
    { VRX_COLOR_RUT,          {  80,  60,  44 } },
    { VRX_COLOR_MUD_RUT,      {  42,  31,  24 } },
    { VRX_COLOR_DIRT_LIGHT,   { 130, 104,  78 } },
    { VRX_COLOR_GRAVEL_LIGHT, { 132, 118,  92 } }
};

const uint8_t *vrx_palette_rgb(unsigned color)
{
    unsigned i;

    if (color >= VRX_COLOR_COUNT) {
        color = VRX_COLOR_ROAD;
    }
    if (vrx_weather_get() != VRX_WEATHER_DRY) {
        for (i = 0; i < sizeof g_wet / sizeof g_wet[0]; i++) {
            if (g_wet[i].color == color) {
                return g_wet[i].rgb;
            }
        }
    }
    return vrx_palette[color];
}

vrx_color vrx_surface_color(unsigned surface)
{
    if (surface == 5u) {
        return VRX_COLOR_DIRT;
    }
    if (surface == 6u) {
        return VRX_COLOR_MUD;
    }
    return surface < 5u ? (vrx_color)(VRX_COLOR_ROAD + (int)surface)
                        : VRX_COLOR_ROAD;
}

void vrx_color_word_rgb(uint16_t word, uint8_t out[3])
{
    unsigned base = VRX_COLOR_BASE(word);
    unsigned keep = 256u - VRX_COLOR_LEVEL(word) * VRX_SHADE_STEP;
    const uint8_t *rgb;
    int i;

    if (base >= VRX_COLOR_COUNT) {
        out[0] = out[1] = out[2] = 0;
        return;
    }
    rgb = vrx_palette_rgb(base);
    for (i = 0; i < 3; i++) {
        out[i] = (uint8_t)((rgb[i] * keep) >> 8);
    }
}
