/* The sky picture on NBG1 (D-SKY-1). See sat_sky.h. */

#include "sat_sky.h"

#include <yaul.h>

#include "sat_cd.h"
#include "sat_lwram.h"
#include "world/vrx_weather.h"

/* Banks 1 and 2 whole. Bank 0 is the HUD's, bank 3 has the back screen and
 * the debug text. */
#define BITMAP  VDP2_VRAM_ADDR(1, 0)
#define PALETTE VDP2_CRAM_ADDR(256) /* the second 256 colours */
#define COLORS  256u
#define SKY_H   256
#define TURN_SHIFT 10 /* 1024 columns = one turn of the camera */

#define LOAD_TRIES 3
#define LOAD_MS    15000u /* for all tries: then the plain sky stays */

/* Window control of NBG1, high byte of WCTLA: window 0 on, the picture shows
 * inside it. */
#define NBG1_WINDOW_MASK 0xFF00u
#define NBG1_IN_WINDOW_0 0x0300u

static sat_sky_load g_load;
static bool g_loaded;
static uint16_t g_clear[COLORS]; /* the picture's colours as painted */

static bool load_picture(void)
{
    static VRX_SLOW_RAM uint16_t sector[SAT_CD_SECTOR_WORDS];
    uint32_t lba, bytes, i;

    g_load.bytes = 0;
    g_load.errors = 0;
    if (!sat_cd_init() || !sat_cd_find("SKY.BIN", sector, &lba, &bytes) ||
        bytes != SAT_SKY_BYTES ||
        !sat_cd_start(lba, SAT_SKY_BYTES / SAT_CD_SECTOR_BYTES)) {
        return false;
    }
    while (g_load.bytes < SAT_SKY_BYTES) {
        bool colors = g_load.bytes == 0; /* the first sector */
        volatile uint16_t *to =
            colors ? (volatile uint16_t *)PALETTE
                   : (volatile uint16_t *)(BITMAP + g_load.bytes -
                                           SAT_CD_SECTOR_BYTES);
        uint32_t words = colors ? COLORS : SAT_CD_SECTOR_WORDS;

        if (!sat_cd_next(sector)) {
            return false;
        }
        for (i = 0; i < words; i++) {
            to[i] = sector[i];
        }
        for (i = 0; i < words; i++) {
            g_load.errors += to[i] != sector[i];
        }
        if (colors) {
            for (i = 0; i < COLORS; i++) {
                g_clear[i] = sector[i];
            }
        }
        g_load.bytes += SAT_CD_SECTOR_BYTES;
    }
    return true;
}

void sat_sky_init(void)
{
    static const vdp2_scrn_bitmap_format_t format = {
        .scroll_screen = VDP2_SCRN_NBG1,
        .ccc = VDP2_SCRN_CCC_PALETTE_256,
        .bitmap_size = VDP2_SCRN_BITMAP_SIZE_1024X256,
        .palette_base = PALETTE,
        .bitmap_base = BITMAP
    };

    /* 256 colours take two reads; the rest is the CPU's. Set before the
     * loading, so that the CPU gets at the banks at any time. */
    vdp2_vram_cycp_get()->pt[1].raw = 0x55EEEEEE;
    vdp2_vram_cycp_get()->pt[2].raw = 0x55EEEEEE;
    vdp2_scrn_bitmap_format_set(&format);
    vdp2_scrn_priority_set(VDP2_SCRN_NBG1, 1);
    sat_sky_hide();
    vdp2_sync();
    vdp2_sync_wait();

    sat_cd_begin(LOAD_MS);
    for (g_load.tries = 0; g_load.tries < LOAD_TRIES && !g_loaded;
         g_load.tries++) {
        g_loaded = load_picture();
    }
    g_load.ms = sat_cd_ms();
}

void sat_sky_colors(void)
{
    volatile uint16_t *cram = (volatile uint16_t *)PALETTE;
    bool wet = vrx_weather_get() != VRX_WEATHER_DRY;
    uint32_t i;

    if (!g_loaded) {
        return;
    }
    for (i = 0; i < COLORS; i++) {
        uint16_t c = g_clear[i];

        if (wet && i != 0) { /* colour 0 is the see-through one */
            unsigned light = ((c & 31u) * 2u + (c >> 5 & 31u) * 5u +
                              (c >> 10 & 31u)) / 8u;
            unsigned grey = 9u + light * 13u / 31u;

            c = (uint16_t)(0x8000u | (grey + 2u) << 10 | (grey + 1u) << 5 |
                           grey);
        }
        cram[i] = c;
    }
}

void sat_sky_view(const vrx_view *view)
{
    vdp2_ioregs_t *regs = vdp2_regs_get();
    int horizon = vrx_view_horizon(view);
    fx32 step = VRX_ONE; /* picture pixels per screen pixel */

    if (!g_loaded || horizon <= 0) {
        sat_sky_hide();
        return;
    }
    if (view->zoom > VRX_ONE) {
        /* A long lens (the replay): the sky as much larger as the rest. The
         * hardware takes steps of 1/256. */
        step = fx32_div(VRX_ONE, view->zoom) & ~0xFF;
        step = step < 0x200 ? 0x200 : step;
    }
    if (vrx_quads_double) {
        step = (step >> 1) & ~0xFF; /* high-res: twice the screen pixels */
    }
    vdp2_scrn_reduction_x_set(VDP2_SCRN_NBG1, step);
    vdp2_scrn_reduction_y_set(VDP2_SCRN_NBG1, step);
    /* The camera's heading in the middle of the screen, the bottom row of
     * the picture on the row above the horizon. */
    vdp2_scrn_scroll_x_set(
        VDP2_SCRN_NBG1,
        (((int32_t)view->yaw << TURN_SHIFT) -
         (VRX_QUADS_CENTER_X << vrx_quads_double) * step) &
            ((1 << (TURN_SHIFT + 16)) - 1));
    vdp2_scrn_scroll_y_set(VDP2_SCRN_NBG1, SKY_H * VRX_ONE - horizon * step);
    /* The bitmap repeats downwards: window 0 ends it at the horizon, where
     * the ground of the back screen starts. Columns count in halves. In
     * high-res the ground is a quad in front of it, and no window needed. */
    regs->wpsx0 = 0;
    regs->wpsy0 = 0;
    regs->wpex0 = (VRX_QUADS_WIDTH - 1) << 1;
    regs->wpey0 = (uint16_t)(horizon - 1);
    regs->wctla = (uint16_t)((regs->wctla & ~NBG1_WINDOW_MASK) |
                             (vrx_quads_double ? 0 : NBG1_IN_WINDOW_0));
    vdp2_scrn_display_set(vdp2_scrn_display_get() | VDP2_SCRN_DISPTP_NBG1);
}

void sat_sky_hide(void)
{
    vdp2_scrn_display_set(vdp2_scrn_display_get() & ~VDP2_SCRN_DISPTP_NBG1);
}

const sat_sky_load *sat_sky_loaded(void)
{
    return &g_load;
}
