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
    {   0,  90,   0 }  /* ground */
};
