/* VDP1 output (S4-5). See sat_video.h. */

#include "sat_video.h"

#include <yaul.h>

#include <string.h>

#include "graphics/vrx_night.h"
#include "sat_lwram.h"
#include "sat_time.h"

/* System clip, local origin, erase, then the quads and the end mark. */
#define FIRST_QUAD 3

/* Night races (D-NGT-3): a quad with different light at its corners has a
 * Gouraud table, 8 bytes. The tables go right after the end mark, four in
 * the place of a command, so one transfer brings both to VDP1: the commands
 * start at the beginning of its memory. */
#define TABLES_PER_COMMAND 4

static vdp1_cmdt_t g_commands[FIRST_QUAD + SAT_VIDEO_MAX_QUADS + 1 +
                              SAT_VIDEO_MAX_QUADS / TABLES_PER_COMMAND + 1];
static vrx_quad g_quads[SAT_VIDEO_MAX_QUADS] __aligned(4);
static vrx_quad_list g_list;
/* VDP1 colour of every palette entry at every shade level (flat shading,
 * vrx_palette.h): [color * VRX_SHADE_LEVELS + level]. */
static uint16_t g_colors[VRX_COLOR_COUNT * VRX_SHADE_LEVELS];

/* The same colours at night. VDP1 adds the Gouraud value of a point less 16
 * to each channel: the command has a colour halfway between dark and light,
 * the table what brings it to each light level. */
#define GOURAUD_NONE 0x4210 /* 16 in each channel: nothing added */
static uint16_t g_night_mid[VRX_COLOR_COUNT * VRX_SHADE_LEVELS];
static uint16_t g_night_gouraud[VRX_COLOR_COUNT * VRX_SHADE_LEVELS]
                               [VRX_NIGHT_LEVELS];
#define BACK_UNKNOWN (-2)
static int g_night = BACK_UNKNOWN; /* what the back screen shows: -1 = day, or the
                          * light level of the ground */

/* Back screen: one colour per row. The table in VRAM has a screen of sky, then
 * a screen of ground; showing it from row VRX_QUADS_HEIGHT - horizon on puts
 * the horizon where it belongs, without writing to it again. */
#define BACK_SCREEN VDP2_VRAM_ADDR(3, 0x01F000)

/* ---- High-res (D-OPT-2) ----
 *
 * 704x480 interlaced: VDP1's framebuffer then holds one field, 1024x256 in 8
 * bits, so every picture is plotted once for the even and once for the odd
 * lines, in the field before the one that shows them. The blank interrupts
 * do that from a command list in VDP1's memory, again and again until the
 * next list is there; two lists take turns. YAUL's own VDP1 sync is idle
 * meanwhile. 8 bits are palette numbers and know no Gouraud shading: a night
 * quad gets the average light of its corners. */
#define HI_WIDTH  (2 * VRX_QUADS_WIDTH)
#define HI_HEIGHT (2 * VRX_QUADS_HEIGHT)
/* Screen mode register: double-density interlace, twice as wide. */
#define TVMD_HIGH 0x00C2u

/* Command 0 sets the clip and jumps to the list that is shown. */
#define HI_QUADS (FIRST_QUAD + 1) /* the ground is a quad as well */
#define HI_LIST(i) (1u + (unsigned)(i) * (HI_QUADS + SAT_VIDEO_MAX_QUADS + 1))
#define COMMAND_JUMP 0x1000u

/* VDP1 registers. */
#define FBCR_CHANGE 0x0003u /* swap at the end of this blank */
#define FBCR_ODD    0x0004u /* plot lines 1, 3, 5 ... */
#define FBCR_DOUBLE 0x0008u
#define PTMR_PLOT   0x0001u

/* Colours 512..767; sprite type C has 8 bits of colour. 0 is transparent and
 * 254 means shadow. */
#define HI_CRAM    512
#define HI_PALETTE 2
#define HI_COLORS  253
static uint8_t g_code[32768] VRX_SLOW_RAM; /* of an RGB555 colour, 0 = none */
static uint16_t g_code_rgb[HI_COLORS + 1];
static int g_codes;

static volatile bool g_high;
static volatile bool g_pending; /* list !g_shown_list is new */
static volatile int g_shown_list;     /* the one being plotted and shown */
static bool g_plotting, g_start, g_fresh; /* interrupts only, as these: */
static unsigned g_field; /* 1: the odd field, lines 0, 2, 4 ... */
static unsigned g_lines; /* 1: lines 1, 3, 5 ... are being plotted */
static volatile uint32_t g_missed;
static int g_ground_row;
/* The VDP2 registers of the new picture, written when it is first shown. */
static uint16_t g_registers[sizeof(vdp2_ioregs_t) / 2];
#define FIRST_REGISTER 7 /* RAMCTL; before it the screen mode and status */

static volatile uint16_t g_plot_start;
static volatile uint16_t g_plot_counts;

static int color_index(uint16_t word)
{
    return (int)(VRX_COLOR_BASE(word) * VRX_SHADE_LEVELS +
                 VRX_COLOR_LEVEL(word));
}

static uint16_t night_color(int index, unsigned level)
{
    return (uint16_t)(g_night_mid[index] + g_night_gouraud[index][level] -
                      GOURAUD_NONE);
}

static void night_colors_init(void)
{
    int i, k;
    unsigned level;

    for (i = 0; i < VRX_COLOR_COUNT * VRX_SHADE_LEVELS; i++) {
        uint16_t word = VRX_COLOR_WORD(i / VRX_SHADE_LEVELS,
                                       i % VRX_SHADE_LEVELS);
        uint8_t dark[3], c[3];
        int mid[3];

        vrx_night_rgb(word, 0, dark);
        vrx_night_rgb(word, VRX_NIGHT_FULL, c);
        for (k = 0; k < 3; k++) {
            mid[k] = ((dark[k] >> 3) + (c[k] >> 3)) / 2;
        }
        g_night_mid[i] = RGB1555(1, mid[0], mid[1], mid[2]).raw;
        for (level = 0; level < VRX_NIGHT_LEVELS; level++) {
            vrx_night_rgb(word, level * VRX_NIGHT_FULL /
                                    (VRX_NIGHT_LEVELS - 1), c);
            for (k = 0; k < 3; k++) {
                c[k] = (uint8_t)((c[k] >> 3) + 16 - mid[k]); /* 0..31 */
            }
            g_night_gouraud[i][level] = RGB1555(0, c[0], c[1], c[2]).raw;
        }
    }
}

static void back_screen_write(uint16_t sky, uint16_t ground)
{
    int i;

    for (i = 0; i < 2 * VRX_QUADS_HEIGHT; i++) {
        MEMORY_WRITE(16, BACK_SCREEN + 2 * i,
                     i < VRX_QUADS_HEIGHT ? sky : ground);
    }
}

/* Sky and ground of the picture, and the drawing mode of the commands. */
static void night_update(void)
{
    int night = vrx_night_on
                    ? (int)(vrx_night_floor() * VRX_NIGHT_LEVELS >> 8)
                    : -1;
    int i;

    if (night == g_night) {
        return;
    }
    g_night = night;
    if (night >= 0) {
        back_screen_write(night_color(color_index(VRX_COLOR_NIGHT_SKY), 0),
                          night_color(color_index(VRX_COLOR_GROUND),
                                      (unsigned)night));
        return;
    }
    back_screen_write(g_colors[color_index(VRX_COLOR_SKY)],
                      g_colors[color_index(VRX_COLOR_GROUND)]);
    for (i = FIRST_QUAD; i < FIRST_QUAD + SAT_VIDEO_MAX_QUADS + 1; i++) {
        vdp1_cmdt_polygon_set(&g_commands[i]);
        g_commands[i].cmd_pmod = 0; /* flat, as sat_video_init */
    }
}

static void on_plot_done(void)
{
    g_plot_counts = (uint16_t)(sat_time_now() - g_plot_start);
}

void sat_video_colors(void)
{
    int i;

    for (i = 0; i < VRX_COLOR_COUNT * VRX_SHADE_LEVELS; i++) {
        uint8_t c[3];

        vrx_color_word_rgb(VRX_COLOR_WORD(i / VRX_SHADE_LEVELS,
                                          i % VRX_SHADE_LEVELS),
                           c);
        g_colors[i] = RGB1555(1, c[0] >> 3, c[1] >> 3, c[2] >> 3).raw;
    }

    memset(g_code, 0, sizeof g_code);
    g_codes = 0;
    night_colors_init();
    g_night = BACK_UNKNOWN;
    night_update(); /* the back screen in these colours */
}

/* The clip and the quad that clears the screen, for 352x240. */
static void low_commands(void)
{
    static const int16_vec2_t clip =
        INT16_VEC2_INITIALIZER(VRX_QUADS_WIDTH - 1, VRX_QUADS_HEIGHT - 1);
    static const int16_vec2_t screen[4] = {
        INT16_VEC2_INITIALIZER(0, 0),
        INT16_VEC2_INITIALIZER(VRX_QUADS_WIDTH - 1, 0),
        INT16_VEC2_INITIALIZER(VRX_QUADS_WIDTH - 1, VRX_QUADS_HEIGHT - 1),
        INT16_VEC2_INITIALIZER(0, VRX_QUADS_HEIGHT - 1)
    };

    vdp1_cmdt_vtx_system_clip_coord_set(&g_commands[0], clip);
    /* The picture starts with a transparent quad over the whole screen: the
     * hardware erase needs the exact field before the swap, which a late
     * picture would miss (D-S4-16). */
    g_commands[2].cmd_colr = 0;
    vdp1_cmdt_vtx_set(&g_commands[2], screen);
}

void sat_video_init(void)
{
    static const int16_vec2_t origin = INT16_VEC2_INITIALIZER(0, 0);
    const vdp1_cmdt_draw_mode_t plain = { .raw = 0 };
    vdp1_env_t env;
    int i;

    sat_video_colors();
    sat_video_horizon(0);

    vdp1_cmdt_system_clip_coord_set(&g_commands[0]);
    vdp1_cmdt_local_coord_set(&g_commands[1]);
    vdp1_cmdt_vtx_local_coord_set(&g_commands[1], origin);
    vdp1_cmdt_polygon_set(&g_commands[2]);
    vdp1_cmdt_draw_mode_set(&g_commands[2], plain);
    low_commands();
    for (i = FIRST_QUAD; i < FIRST_QUAD + SAT_VIDEO_MAX_QUADS; i++) {
        vdp1_cmdt_polygon_set(&g_commands[i]);
        vdp1_cmdt_draw_mode_set(&g_commands[i], plain);
    }

    vdp1_env_default_init(&env);
    env.erase_color = RGB1555(0, 0, 0, 0);
    vdp1_env_set(&env);
    vdp1_sync_interval_set(-1);
    vdp1_sync_mode_set(VDP1_SYNC_MODE_CHANGE_ONLY);
    vdp2_sprite_priority_set(0, 6);

    scu_ic_ihr_set(SCU_IC_INTERRUPT_SPRITE_END, on_plot_done);
    scu_ic_mask_chg(~SCU_IC_MASK_SPRITE_END, SCU_IC_MASK_NONE);
}

void sat_video_horizon(int row)
{
    static const rgb1555_t unused; /* only vdp2_scrn_back_sync copies it */

    if (g_high) {
        /* All sky, and the ground is a quad: how the table of rows counts
         * in an interlaced screen does not matter then. */
        rgb1555_t sky;

        sky.raw = vrx_night_on
                      ? night_color(color_index(VRX_COLOR_NIGHT_SKY), 0)
                      : g_colors[color_index(VRX_COLOR_SKY)];
        vdp2_scrn_back_color_set(BACK_SCREEN, sky);
        g_ground_row = row;
        return;
    }

    vdp2_scrn_back_buffer_set(BACK_SCREEN + 2 * (VRX_QUADS_HEIGHT - row),
                              &unused, VRX_QUADS_HEIGHT);
}

vrx_quad_list *sat_video_begin(void)
{
    vrx_quad_list_init(&g_list, g_quads, SAT_VIDEO_MAX_QUADS);
    return &g_list;
}

/* Eight numbers as four words: memcpy was a call for every quad (D-SFD-1). */
typedef uint32_t __attribute__((may_alias)) word;

static inline void copy_corners(vdp1_cmdt_t *cmd, const vrx_quad *q)
{
    const word *from = (const word *)(const void *)q->v;
    word *to = (word *)(void *)cmd->cmd_vertices;

    to[0] = from[0];
    to[1] = from[1];
    to[2] = from[2];
    to[3] = from[3];
}

/* The split screen: on while the quads of a half are written. */
#define DRAW_CLIPPED 0x0400u /* inside the window of COMMAND_WINDOW */
#define COMMAND_WINDOW 0x0008u
#define COMMAND_ORIGIN 0x000Au
static uint16_t g_clipped;

/* Drawing mode of a quad: bit 8 is VDP1's mesh. */
static inline uint16_t mode_of(const vrx_quad *q)
{
    return (uint16_t)(g_clipped | (q->color & VRX_COLOR_MESH) >> 7);
}

/* The commands of a picture while they are written. */
typedef struct writer {
    vdp1_cmdt_t *cmd;
    int left;         /* room */
    uint16_t *table;  /* night: where the next Gouraud table goes, */
    unsigned address; /* its address / 8, as VDP1 wants it, */
    int tables;       /* and how many there are */
} writer;

static void put_quads(writer *w, const vrx_quad *q, int count)
{
    vdp1_cmdt_t *cmd = w->cmd;
    int i;

    count = count < w->left ? count : w->left;
    for (i = 0; i < count; i++, q++, cmd++) {
        cmd->cmd_ctrl = VDP1_CMDT_POLYGON;
        cmd->cmd_pmod = mode_of(q);
        cmd->cmd_colr = g_colors[color_index(q->color)];
        copy_corners(cmd, q);
    }
    w->cmd = cmd;
    w->left -= count;
}

/* The same for a night picture. */
static void put_night_quads(writer *w, const vrx_quad *q, int count)
{
    vdp1_cmdt_t *cmd = w->cmd;
    uint16_t *g = w->table;
    int i;

    count = count < w->left ? count : w->left;
    for (i = 0; i < count; i++, q++, cmd++) {
        int color = color_index(q->color);
        const uint16_t *lit = g_night_gouraud[color];
        unsigned light = q->light;

        /* The place may have held the end mark or tables. */
        cmd->cmd_ctrl = VDP1_CMDT_POLYGON;
        cmd->cmd_link = 0;
        if (light == (light & 15u) * 0x1111u || lit[0] == lit[15]) {
            cmd->cmd_pmod = mode_of(q);
            cmd->cmd_colr = night_color(color, light & 15u);
        } else {
            cmd->cmd_pmod = (uint16_t)(VDP1_CMDT_CC_GOURAUD | mode_of(q));
            cmd->cmd_colr = g_night_mid[color];
            cmd->cmd_grda = (uint16_t)(w->address + (unsigned)w->tables++);
            g[0] = lit[light & 15u];
            g[1] = lit[light >> 4 & 15u];
            g[2] = lit[light >> 8 & 15u];
            g[3] = lit[light >> 12];
            g += 4;
        }
        copy_corners(cmd, q);
    }
    w->table = g;
    w->cmd = cmd;
    w->left -= count;
}

/* The number of an RGB555 colour, a new one if it is not there yet: close
 * ones share at night, where there are hundreds, and all do when the palette
 * is full. */
static unsigned hi_color(uint16_t rgb)
{
    int near = vrx_night_on ? 1 : 0, best = 32, found = 0, i, k;

    rgb &= 0x7FFFu;
    if (g_code[rgb] != 0) {
        return g_code[rgb];
    }
    for (i = 1; i <= g_codes && best > 0; i++) {
        int far = 0;

        for (k = 0; k < 15; k += 5) {
            int d = (rgb >> k & 31) - (g_code_rgb[i] >> k & 31);

            d = d < 0 ? -d : d;
            far = d > far ? d : far;
        }
        if (far < best) {
            best = far;
            found = i;
        }
    }
    if (best > near && g_codes < HI_COLORS) {
        found = ++g_codes;
        g_code_rgb[found] = rgb;
        MEMORY_WRITE(16, VDP2_CRAM_ADDR(HI_CRAM + found), 0x8000u | rgb);
    }
    g_code[rgb] = (uint8_t)found;
    return (unsigned)found;
}

static void put_high_quads(writer *w, const vrx_quad *q, int count)
{
    vdp1_cmdt_t *cmd = w->cmd;
    int i;

    count = count < w->left ? count : w->left;
    for (i = 0; i < count; i++, q++, cmd++) {
        int color = color_index(q->color);
        uint16_t rgb = g_colors[color];

        if (vrx_night_on) {
            unsigned light = q->light;

            light = ((light & 15u) + (light >> 4 & 15u) +
                     (light >> 8 & 15u) + (light >> 12) + 2u) / 4u;
            rgb = night_color(color, light);
        }
        cmd->cmd_ctrl = VDP1_CMDT_POLYGON;
        cmd->cmd_link = 0;
        cmd->cmd_pmod = mode_of(q);
        cmd->cmd_colr = (uint16_t)hi_color(rgb);
        copy_corners(cmd, q);
    }
    w->cmd = cmd;
    w->left -= count;
}

/* The full width from row y0 to row y1. */
static void band(vdp1_cmdt_t *cmd, int y0, int y1, unsigned color)
{
    const int16_vec2_t corners[4] = {
        INT16_VEC2_INITIALIZER(0, (int16_t)y0),
        INT16_VEC2_INITIALIZER(HI_WIDTH - 1, (int16_t)y0),
        INT16_VEC2_INITIALIZER(HI_WIDTH - 1, (int16_t)y1),
        INT16_VEC2_INITIALIZER(0, (int16_t)y1)
    };

    cmd->cmd_ctrl = VDP1_CMDT_POLYGON;
    cmd->cmd_link = 0;
    cmd->cmd_pmod = 0;
    cmd->cmd_colr = (uint16_t)color;
    vdp1_cmdt_vtx_set(cmd, corners);
}

/* Ground from the horizon down, nothing (the sky of the VDP2) above it. */
static void put_ground(void)
{
    int index = color_index(VRX_COLOR_GROUND), row = g_ground_row;
    unsigned ground = hi_color(
        vrx_night_on ? night_color(index, vrx_night_floor() *
                                              VRX_NIGHT_LEVELS >> 8)
                     : g_colors[index]);

    band(&g_commands[2], row < HI_HEIGHT ? row : HI_HEIGHT - 1,
         HI_HEIGHT - 1, ground);
    band(&g_commands[3], 0, row > 0 ? row - 1 : 0, row > 0 ? 0 : ground);
}

/* The finished commands to the list that is not in use. */
static void high_send(int count)
{
    while (g_pending) {
    }
    vdp1_sync_cmdt_put(g_commands, (uint16_t)count,
                       (uint16_t)HI_LIST(!g_shown_list));
    vdp1_sync_put_wait();
    memcpy(g_registers, vdp2_regs_get(), sizeof g_registers);
    __asm__ volatile("" : : : "memory"); /* the registers before the flag */
    g_pending = true;
}

void sat_video_blank_in(void)
{
    volatile vdp1_ioregs_t *vdp1 = (volatile vdp1_ioregs_t *)VDP1_IOREG_BASE;
    volatile uint16_t *vdp2 = (volatile uint16_t *)VDP2_IOREG_BASE;
    unsigned i;

    if (!g_high) {
        return;
    }
    g_start = false;
    if (g_plotting) {
        /* The coming field is the other one, and shows lines 1, 3, 5 ... if
         * it is the even one, that is if this one is odd. */
        if (!vdp1_transfer_status_get().cef || g_lines != g_field) {
            g_missed++;
            return;
        }
        if (g_fresh) {
            for (i = FIRST_REGISTER; i < sizeof g_registers / 2; i++) {
                vdp2[i] = g_registers[i];
            }
            g_fresh = false;
        }
    }
    /* What is plotted in the coming field shows in the one after it. */
    g_lines = !g_field;
    vdp1->fbcr = (uint16_t)(FBCR_CHANGE | FBCR_DOUBLE |
                            (g_lines ? FBCR_ODD : 0u));
    g_start = true;
}

void sat_video_blank_out(void)
{
    volatile vdp1_ioregs_t *vdp1 = (volatile vdp1_ioregs_t *)VDP1_IOREG_BASE;
    int limit = 20000;

    if (!g_high) {
        return;
    }
    /* The framebuffers have changed when the first row starts. */
    while (vdp2_tvmd_vblank_in() && --limit > 0) {
    }
    g_field = vdp2_tvmd_field_scan_get() != 0;
    if (!g_start) {
        return;
    }
    if (g_pending) {
        g_shown_list = !g_shown_list;
        MEMORY_WRITE(16, VDP1_VRAM(2),
                     HI_LIST(g_shown_list) * sizeof(vdp1_cmdt_t) / 8);
        g_fresh = true;
        g_pending = false;
    } else if (!g_plotting) {
        return; /* no picture yet */
    }
    g_plotting = true;
    g_plot_start = sat_time_now();
    vdp1->ptmr = PTMR_PLOT;
}

/* A new screen mode: nothing but the back screen shows until the picture
 * after it, whose registers bring the VDP1 layer back. */
static void mode_set(bool high)
{
    static uint32_t text_reads;
    static uint16_t text_layer;
    vdp2_vram_cycp_bank_t *reads = &vdp2_vram_cycp_get()->pt[3];
    fix16_t step = high ? FIX16(0.5f) : FIX16(1.0f);
    vdp1_env_t env;

    vdp2_sprite_priority_set(0, 0);
    vdp2_sprite_priority_set(1, 0);
    if (high) {
        text_layer = vdp2_scrn_display_get() & VDP2_SCRN_DISPTP_NBG3;
    }
    vdp2_scrn_display_set(0);
    vdp2_sync();
    vdp2_sync_wait();

    /* Not with vdp2_tvmd_display_res_set: YAUL's text layer stops the program
     * on a screen wider than 64 letters. The CPUs' clock is the same in both
     * modes. */
    vdp2_regs_get()->tvmd = (uint16_t)(high
        ? vdp2_regs_get()->tvmd | TVMD_HIGH
        : vdp2_regs_get()->tvmd & ~TVMD_HIGH);
    vdp1_env_default_init(&env);
    env.erase_color = RGB1555(0, 0, 0, 0);
    env.bpp = high ? VDP1_ENV_BPP_8 : VDP1_ENV_BPP_16;
    env.color_mode = high ? VDP1_ENV_COLOR_MODE_PALETTE
                          : VDP1_ENV_COLOR_MODE_RGB_PALETTE;
    env.sprite_type = high ? 0xC : 0;
    vdp1_env_set(&env);
    vdp2_regs_get()->craofb = high ? HI_PALETTE << 4 : 0;
    /* The HUD's pixels stay as large as they are; the sky picture sets its
     * own. The text layer cannot be enlarged, and of the eight reads of a
     * cell only the first four are left in high-res. */
    vdp2_scrn_reduction_x_set(VDP2_SCRN_NBG0, step);
    vdp2_scrn_reduction_y_set(VDP2_SCRN_NBG0, step);
    if (high) {
        text_reads = reads->raw;
        reads->raw = 0x37EEEEEE;
    } else {
        reads->raw = text_reads;
        vdp2_scrn_display_set(text_layer);
    }
    vdp2_sync();
    vdp2_sync_wait();
    vdp2_sprite_priority_set(0, 6);
    vdp2_sprite_priority_set(1, 6);
}

void sat_video_high_res(bool on)
{
    volatile vdp1_ioregs_t *vdp1 = (volatile vdp1_ioregs_t *)VDP1_IOREG_BASE;
    int limit = 1000000;

    if (on == g_high) {
        return;
    }
    if (on) {
        vdp1_sync_wait(); /* the last picture shows */
        mode_set(true);
        g_commands[0].cmd_vertices[2].x = HI_WIDTH - 1;
        g_commands[0].cmd_vertices[2].y = HI_HEIGHT - 1;
        /* Command 0 of VDP1's memory: the clip, then the jump to a list. */
        MEMORY_WRITE(16, VDP1_VRAM(0), COMMAND_JUMP |
                                           g_commands[0].cmd_ctrl);
        MEMORY_WRITE(16, VDP1_VRAM(0x14), HI_WIDTH - 1);
        MEMORY_WRITE(16, VDP1_VRAM(0x16), HI_HEIGHT - 1);
        g_pending = g_plotting = g_start = g_fresh = false;
        g_missed = 0;
        g_field = vdp2_tvmd_field_scan_get() != 0;
        vrx_quads_set_double(1);
        g_high = true;
        return;
    }
    while (g_pending && --limit > 0) {
    }
    g_high = false; /* no plot starts from here on */
    while (g_plotting && !vdp1_transfer_status_get().cef && --limit > 0) {
    }
    vdp1->ptmr = 0;
    vrx_quads_set_double(0);
    mode_set(false);
    vdp1_sync_interval_set(-1);
    low_commands();
    {
        int i;

        for (i = FIRST_QUAD; i < FIRST_QUAD + SAT_VIDEO_MAX_QUADS + 2; i++) {
            vdp1_cmdt_polygon_set(&g_commands[i]);
            g_commands[i].cmd_pmod = 0;
        }
    }
    g_night = BACK_UNKNOWN;
    night_update();
    sat_video_horizon(VRX_QUADS_HEIGHT / 2);
}

uint32_t sat_video_fields_missed(void)
{
    return g_missed;
}

int sat_video_colors_used(void)
{
    return g_codes;
}

typedef void (*put_function)(writer *, const vrx_quad *, int);

/* Quads from .. to - 1 of the list, with the cars in their gaps. */
static void put_list(writer *w, put_function put, int from, int to,
                     const vrx_cars_apart *cars)
{
    int i;

    for (i = 0; cars != NULL && i < cars->gaps; i++) {
        int first = cars->first[cars->gap[i].car];

        put(w, &g_quads[from], cars->gap[i].at - from);
        from = cars->gap[i].at;
        put(w, &cars->list.quads[first],
            cars->first[cars->gap[i].car + 1] - first);
    }
    put(w, &g_quads[from], to - from);
}

static int cars_count(const vrx_cars_apart *cars)
{
    int count = 0, i;

    for (i = 0; cars != NULL && i < cars->gaps; i++) {
        count += cars->first[cars->gap[i].car + 1] -
                 cars->first[cars->gap[i].car];
    }
    return count;
}

/* The window on the screen for what follows, and where its picture goes. */
#define HALF_COMMANDS 2
static void put_half(writer *w, int half)
{
    vdp1_cmdt_t *cmd = w->cmd;
    int top = half * SAT_VIDEO_HALF;

    if (w->left < HALF_COMMANDS) {
        return;
    }
    memset(cmd, 0, HALF_COMMANDS * sizeof *cmd);
    cmd[0].cmd_ctrl = COMMAND_WINDOW;
    cmd[0].cmd_vertices[0].y = (int16_t)top;
    cmd[0].cmd_vertices[2].x = VRX_QUADS_WIDTH - 1;
    cmd[0].cmd_vertices[2].y = (int16_t)(top + SAT_VIDEO_HALF - 1);
    cmd[1].cmd_ctrl = COMMAND_ORIGIN;
    cmd[1].cmd_vertices[0].y = (int16_t)(top - SAT_VIDEO_CROP);
    w->cmd += HALF_COMMANDS;
    w->left -= HALF_COMMANDS;
}

/* second: where the lower half begins, -1 = one whole picture. */
static uint32_t draw(int second, const vrx_cars_apart *cars,
                     const vrx_cars_apart *second_cars)
{
    static int end; /* where the last list ended */
    put_function put =
        g_high ? put_high_quads : vrx_night_on ? put_night_quads : put_quads;
    int first_quad = g_high ? HI_QUADS : FIRST_QUAD;
    writer w;
    int asked = g_list.count + cars_count(cars) + cars_count(second_cars) +
                (second >= 0 ? 2 * HALF_COMMANDS : 0);
    int total;

    night_update();
    if (end != 0) {
        g_commands[end].cmd_ctrl = VDP1_CMDT_POLYGON;
    }
    total = asked < SAT_VIDEO_MAX_QUADS ? asked : SAT_VIDEO_MAX_QUADS;
    end = first_quad + total;
    if (g_high) {
        put_ground();
    }
    w.cmd = &g_commands[first_quad];
    w.left = total;
    w.table = (uint16_t *)&g_commands[end + 1];
    w.address = (unsigned)(end + 1) * sizeof(vdp1_cmdt_t) / 8;
    w.tables = 0;
    if (second >= 0) {
        g_clipped = DRAW_CLIPPED;
        put_half(&w, 0);
        put_list(&w, put, 0, second, cars);
        put_half(&w, 1);
        put_list(&w, put, second, g_list.count, second_cars);
        g_clipped = 0;
    } else {
        put_list(&w, put, 0, g_list.count, cars);
    }
    vdp1_cmdt_end_set(&g_commands[end]);
    if (g_high) {
        high_send(end + 1);
        return (uint32_t)(asked - total);
    }

    vdp1_sync_wait();
    vdp1_sync_cmdt_put(g_commands,
                       (uint16_t)(end + 1 +
                                  (w.tables + TABLES_PER_COMMAND - 1) /
                                      TABLES_PER_COMMAND), 0);
    vdp1_sync_put_wait();
    g_plot_start = sat_time_now();
    vdp1_sync_render();
    return (uint32_t)(asked - total);
}

uint32_t sat_video_draw(const vrx_cars_apart *cars)
{
    return draw(-1, cars, NULL);
}

uint32_t sat_video_draw_halves(int second, const vrx_cars_apart *a,
                               const vrx_cars_apart *b)
{
    return draw(second, a, b);
}

void sat_video_show(void)
{
    if (g_high) {
        return; /* the blank interrupts do it */
    }
    vdp1_sync();
    vdp2_sync();
}

uint32_t sat_video_plot_time(void)
{
    return g_plot_counts;
}
