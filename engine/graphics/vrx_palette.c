/* World colours (D-S3-18/27/47). See vrx_palette.h. */

#include "graphics/vrx_palette.h"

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
    { 255, 222, 150 }, /* street lamp */
    { 150, 155, 180 }, /* star */
    {   8,  10,  32 }  /* night sky */
};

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
    int i;

    if (base >= VRX_COLOR_COUNT) {
        out[0] = out[1] = out[2] = 0;
        return;
    }
    for (i = 0; i < 3; i++) {
        out[i] = (uint8_t)((vrx_palette[base][i] * keep) >> 8);
    }
}
