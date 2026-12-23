/* VDP1 output (S4-5). See sat_video.h. */

#include "sat_video.h"

#include <yaul.h>

#include "sat_time.h"

/* System clip, local origin, erase, then the quads and the end mark. */
#define FIRST_QUAD 3

static vdp1_cmdt_t g_commands[FIRST_QUAD + SAT_VIDEO_MAX_QUADS + 1];
static vrx_quad g_quads[SAT_VIDEO_MAX_QUADS] __aligned(4);
static vrx_quad_list g_list;
/* VDP1 colour of every palette entry at every shade level (flat shading,
 * vrx_palette.h): [color * VRX_SHADE_LEVELS + level]. */
static uint16_t g_colors[VRX_COLOR_COUNT * VRX_SHADE_LEVELS];

/* Back screen: one colour per row. The table in VRAM has a screen of sky, then
 * a screen of ground; showing it from row VRX_QUADS_HEIGHT - horizon on puts
 * the horizon where it belongs, without writing to it again. */
#define BACK_SCREEN VDP2_VRAM_ADDR(3, 0x01F000)

static volatile uint16_t g_plot_start;
static volatile uint16_t g_plot_counts;

static void on_plot_done(void)
{
    g_plot_counts = (uint16_t)(sat_time_now() - g_plot_start);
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

    for (i = 0; i < VRX_COLOR_COUNT * VRX_SHADE_LEVELS; i++) {
        uint8_t c[3];

        vrx_color_word_rgb(VRX_COLOR_WORD(i / VRX_SHADE_LEVELS,
                                          i % VRX_SHADE_LEVELS),
                           c);
        g_colors[i] = RGB1555(1, c[0] >> 3, c[1] >> 3, c[2] >> 3).raw;
    }

    for (i = 0; i < 2 * VRX_QUADS_HEIGHT; i++) {
        MEMORY_WRITE(16, BACK_SCREEN + 2 * i,
                     g_colors[(i < VRX_QUADS_HEIGHT ? VRX_COLOR_SKY
                                                    : VRX_COLOR_GROUND) *
                              VRX_SHADE_LEVELS]);
    }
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

/* `count` quads into the command table from place `at` on; returns the place
 * after them. */
static int put_quads(int at, const vrx_quad *q, int count)
{
    vdp1_cmdt_t *cmd = &g_commands[FIRST_QUAD + at];
    int i;

    if (count > SAT_VIDEO_MAX_QUADS - at) {
        count = SAT_VIDEO_MAX_QUADS - at;
    }
    for (i = 0; i < count; i++, q++, cmd++) {
        cmd->cmd_colr = g_colors[VRX_COLOR_BASE(q->color) * VRX_SHADE_LEVELS +
                                 VRX_COLOR_LEVEL(q->color)];
        copy_corners(cmd, q);
    }
    return at + count;
}

uint32_t sat_video_draw(const vrx_cars_apart *cars)
{
    static int end; /* where the last list ended */
    int from = 0, at = 0, asked = g_list.count, i;

    if (end != 0) {
        g_commands[end].cmd_ctrl = VDP1_CMDT_POLYGON;
    }
    for (i = 0; cars != NULL && i < cars->gaps; i++) {
        int first = cars->first[cars->gap[i].car];
        int count = cars->first[cars->gap[i].car + 1] - first;

        at = put_quads(at, &g_quads[from], cars->gap[i].at - from);
        from = cars->gap[i].at;
        at = put_quads(at, &cars->list.quads[first], count);
        asked += count;
    }
    at = put_quads(at, &g_quads[from], g_list.count - from);
    end = FIRST_QUAD + at;
    vdp1_cmdt_end_set(&g_commands[end]);

    vdp1_sync_wait();
    vdp1_sync_cmdt_put(g_commands, (uint16_t)(end + 1), 0);
    vdp1_sync_put_wait();
    g_plot_start = sat_time_now();
    vdp1_sync_render();
    return (uint32_t)(asked - at);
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
