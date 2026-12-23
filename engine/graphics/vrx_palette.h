#ifndef VRX_GRAPHICS_VRX_PALETTE_H
#define VRX_GRAPHICS_VRX_PALETTE_H

/* Flat colours of everything drawn in the world (S4-4). One table for every
 * backend: the PC writes them to its framebuffer, the Saturn converts them
 * to RGB555 once. */

#include <stdint.h>

#define VRX_AUTUMN_COLORS 5

typedef enum vrx_color {
    VRX_COLOR_ROAD = 0, /* + vrx_surface: dry, wet, grass, gravel, kerbs
                         * (dirt: VRX_COLOR_DIRT, vrx_surface_color) */
    VRX_COLOR_START_LINE = 5,
    VRX_COLOR_CAR,
    VRX_COLOR_TYRE,
    VRX_COLOR_BARRIER_RED,
    VRX_COLOR_BARRIER_WHITE,
    VRX_COLOR_TRUNK,
    VRX_COLOR_LEAF,
    VRX_COLOR_LEAF_DARK,
    VRX_COLOR_GANTRY,
    VRX_COLOR_GANTRY_BEAM,
    VRX_COLOR_SKY,
    VRX_COLOR_GROUND,
    VRX_COLOR_OPPONENT, /* + 0..4: body and nose of opponent 1..5 (S5-1) */
    /* S5-8: added at the end so every older colour keeps its number. */
    VRX_COLOR_DIRT = VRX_COLOR_OPPONENT + 5, /* dirt road */
    VRX_COLOR_EARTH,                         /* embankment sides */
    VRX_COLOR_CONCRETE,                      /* tunnel walls */
    /* Car models (vrx_car_models.h): parts that are not body coloured. */
    VRX_COLOR_GLASS,
    VRX_COLOR_TRIM,       /* bumpers, sills, interior, grille */
    VRX_COLOR_TAIL_LIGHT,
    VRX_COLOR_HEAD_LIGHT,
    /* Pre-race menus (vrx_menu.h, D-MENU-3). */
    VRX_COLOR_MENU_BG,
    VRX_COLOR_MENU_PANEL,  /* inside a square */
    VRX_COLOR_MENU_BLACK,  /* square not selected */
    VRX_COLOR_MENU_YELLOW, /* square or item selected */
    VRX_COLOR_MENU_TEXT,
    VRX_COLOR_MENU_DIM,    /* items that cannot be picked yet */
    VRX_COLOR_MENU_TRACK,  /* circuit lines */
    /* Road marks (vrx_road_marks.h, D-MARK-1). */
    VRX_COLOR_ROAD_LINE,  /* edge and centre lines */
    VRX_COLOR_SKID,       /* skid marks */
    VRX_COLOR_PATCH_LIGHT, /* patched asphalt, lighter */
    VRX_COLOR_PATCH_DARK,  /* patched asphalt, darker */
    VRX_COLOR_MUD,         /* mud road (Sidewinder, D-SW-3) */
    /* Off-road marks (vrx_road_marks.h, D-OFFM-1). */
    VRX_COLOR_RUT,          /* tyre ruts and slide marks in dirt */
    VRX_COLOR_MUD_RUT,      /* the same in mud */
    VRX_COLOR_DIRT_LIGHT,   /* dry, packed tops of bumps and jump lips */
    VRX_COLOR_GRAVEL_LIGHT, /* loose stones on gravel */
    VRX_COLOR_BRAKE_LIGHT,  /* tail lights while braking (D-BRK-1) */
    /* Trees in autumn (D-SCN-1): 5 leaf colours, then their dark sides. */
    VRX_COLOR_AUTUMN,
    VRX_COLOR_AUTUMN_DARK = VRX_COLOR_AUTUMN + VRX_AUTUMN_COLORS,
    /* Large scenery (D-SCN-1), from tools/gen_props.py. */
    VRX_COLOR_SCN_WALL = VRX_COLOR_AUTUMN_DARK + VRX_AUTUMN_COLORS,
    VRX_COLOR_SCN_ROOF,
    VRX_COLOR_SCN_FASCIA,
    VRX_COLOR_SCN_STEEL,
    VRX_COLOR_SCN_SEAT_R,
    VRX_COLOR_SCN_SEAT_B,
    VRX_COLOR_SCN_SEAT_Y,
    VRX_COLOR_SCN_SEAT_W,
    VRX_COLOR_SCN_LAMP,
    VRX_COLOR_SCN_BOARD,
    VRX_COLOR_SCN_BOARD_T,
    VRX_COLOR_SCN_ROCK,
    VRX_COLOR_SCN_ROCKDARK,
    VRX_COLOR_SCN_MOSS,
    VRX_COLOR_SCN_HILL,
    VRX_COLOR_SCN_PEAK,
    VRX_COLOR_SCN_DARK,
    VRX_COLOR_SCN_CREAM,
    VRX_COLOR_SCN_BRICK,
    VRX_COLOR_SCN_WHITE,
    VRX_COLOR_SCN_BLUE,
    VRX_COLOR_SCN_SLATE,
    VRX_COLOR_SCN_TILE,
    VRX_COLOR_SCN_BROWN,
    VRX_COLOR_SCN_BARN,
    VRX_COLOR_SCN_GLASS,
    VRX_COLOR_SCN_DOOR,
    VRX_COLOR_SCN_METAL,
    VRX_COLOR_SCN_GREEN,
    VRX_COLOR_SCN_AWN_R,
    VRX_COLOR_SCN_AWN_G,
    VRX_COLOR_SCN_AWN_Y,
    /* Night races (vrx_night.h, D-NGT-2): these keep their colour, and stay
     * last (vrx_night_glows). */
    VRX_COLOR_LAMP,         /* street lamps */
    VRX_COLOR_STAR,
    VRX_COLOR_NIGHT_SKY,
    VRX_COLOR_COUNT
} vrx_color;

/* Road colour of a vrx_surface (S5-8): VRX_COLOR_ROAD + surface for the
 * first five, VRX_COLOR_DIRT for dirt, VRX_COLOR_MUD for mud. */
vrx_color vrx_surface_color(unsigned surface);

extern const uint8_t vrx_palette[VRX_COLOR_COUNT][3]; /* R, G, B, dry */

/* A colour in the weather set (vrx_weather.h, D-RAIN-4): in rain the road
 * and the ground are darker and the sky is grey. */
const uint8_t *vrx_palette_rgb(unsigned color);

/* Flat shading (one light level per polygon). A colour word is a vrx_color
 * in the low byte and a shade level in the next bits: level 0 is the
 * palette colour itself, each level darker by VRX_SHADE_STEP / 256. A plain
 * vrx_color is a colour word of level 0, so unshaded drawing is unchanged. */
#define VRX_SHADE_SHIFT  8
#define VRX_SHADE_LEVELS 8
#define VRX_SHADE_STEP   20 /* the darkest level keeps 116 / 256 */

#define VRX_COLOR_WORD(color, level) \
    ((uint16_t)((unsigned)(color) | ((unsigned)(level) << VRX_SHADE_SHIFT)))
/* Added to a colour word: only every other pixel is drawn, like a mesh
 * (D-SFT-2). For backends whose hardware does that. */
#define VRX_COLOR_MESH 0x8000u
#define VRX_COLOR_BASE(word)  ((vrx_color)((word) & 0xFFu))
#define VRX_COLOR_LEVEL(word) (((unsigned)(word) >> VRX_SHADE_SHIFT) & 7u)

/* RGB of a colour word, in the weather set. */
void vrx_color_word_rgb(uint16_t word, uint8_t out[3]);

#endif /* VRX_GRAPHICS_VRX_PALETTE_H */
