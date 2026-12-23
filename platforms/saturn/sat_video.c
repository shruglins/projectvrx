/* VDP1 output (S4-5). See sat_video.h. */

#include "sat_video.h"

#include <yaul.h>

#include "graphics/vrx_night.h"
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

    night_colors_init();
    g_night = BACK_UNKNOWN;
    night_update(); /* the back screen in these colours */
}

void sat_video_init(void)
{
    static const int16_vec2_t clip =
        INT16_VEC2_INITIALIZER(VRX_QUADS_WIDTH - 1, VRX_QUADS_HEIGHT - 1);
    static const int16_vec2_t origin = INT16_VEC2_INITIALIZER(0, 0);
    static const int16_vec2_t screen[4] = {
        INT16_VEC2_INITIALIZER(0, 0),
        INT16_VEC2_INITIALIZER(VRX_QUADS_WIDTH - 1, 0),
        INT16_VEC2_INITIALIZER(VRX_QUADS_WIDTH - 1, VRX_QUADS_HEIGHT - 1),
        INT16_VEC2_INITIALIZER(0, VRX_QUADS_HEIGHT - 1)
    };
    const vdp1_cmdt_draw_mode_t plain = { .raw = 0 };
    vdp1_env_t env;
    int i;

    sat_video_colors();
    sat_video_horizon(0);

    vdp1_cmdt_system_clip_coord_set(&g_commands[0]);
    vdp1_cmdt_vtx_system_clip_coord_set(&g_commands[0], clip);
    vdp1_cmdt_local_coord_set(&g_commands[1]);
    vdp1_cmdt_vtx_local_coord_set(&g_commands[1], origin);
    /* The picture starts with a transparent quad over the whole screen: the
     * hardware erase needs the exact field before the swap, which a late
     * picture would miss (D-S4-16). */
    vdp1_cmdt_polygon_set(&g_commands[2]);
    vdp1_cmdt_draw_mode_set(&g_commands[2], plain);
    g_commands[2].cmd_colr = 0;
    vdp1_cmdt_vtx_set(&g_commands[2], screen);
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
            cmd->cmd_pmod = 0;
            cmd->cmd_colr = night_color(color, light & 15u);
        } else {
            cmd->cmd_pmod = VDP1_CMDT_CC_GOURAUD;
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

uint32_t sat_video_draw(const vrx_cars_apart *cars)
{
    static int end; /* where the last list ended */
    void (*put)(writer *, const vrx_quad *, int) =
        vrx_night_on ? put_night_quads : put_quads;
    writer w;
    int from = 0, asked = g_list.count, total, i;

    night_update();
    if (end != 0) {
        g_commands[end].cmd_ctrl = VDP1_CMDT_POLYGON;
    }
    for (i = 0; cars != NULL && i < cars->gaps; i++) {
        asked += cars->first[cars->gap[i].car + 1] -
                 cars->first[cars->gap[i].car];
    }
    total = asked < SAT_VIDEO_MAX_QUADS ? asked : SAT_VIDEO_MAX_QUADS;
    end = FIRST_QUAD + total;
    w.cmd = &g_commands[FIRST_QUAD];
    w.left = total;
    w.table = (uint16_t *)&g_commands[end + 1];
    w.address = (unsigned)(end + 1) * sizeof(vdp1_cmdt_t) / 8;
    w.tables = 0;
    for (i = 0; cars != NULL && i < cars->gaps; i++) {
        int first = cars->first[cars->gap[i].car];

        put(&w, &g_quads[from], cars->gap[i].at - from);
        from = cars->gap[i].at;
        put(&w, &cars->list.quads[first],
            cars->first[cars->gap[i].car + 1] - first);
    }
    put(&w, &g_quads[from], g_list.count - from);
    vdp1_cmdt_end_set(&g_commands[end]);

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

void sat_video_show(void)
{
    vdp1_sync();
    vdp2_sync();
}

uint32_t sat_video_plot_time(void)
{
    return g_plot_counts;
}
