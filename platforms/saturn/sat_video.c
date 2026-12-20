/* VDP1 output (S4-5). See sat_video.h. */

#include "sat_video.h"

#include <yaul.h>

#include <string.h>

#include "sat_time.h"

/* System clip, local origin, erase, then the quads and the end mark. */
#define FIRST_QUAD 3

static vdp1_cmdt_t g_commands[FIRST_QUAD + SAT_VIDEO_MAX_QUADS + 1];
static vrx_quad g_quads[SAT_VIDEO_MAX_QUADS];
static vrx_quad_list g_list;
static uint16_t g_colors[VRX_COLOR_COUNT]; /* VDP1 colour words */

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

    for (i = 0; i < VRX_COLOR_COUNT; i++) {
        const uint8_t *c = vrx_palette[i];

        g_colors[i] = RGB1555(1, c[0] >> 3, c[1] >> 3, c[2] >> 3).raw;
    }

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

vrx_quad_list *sat_video_begin(void)
{
    vrx_quad_list_init(&g_list, g_quads, SAT_VIDEO_MAX_QUADS);
    return &g_list;
}

void sat_video_draw(void)
{
    static int end; /* where the last list ended */
    const vrx_quad *q = g_quads;
    vdp1_cmdt_t *cmd = &g_commands[FIRST_QUAD];
    int i;

    if (end != 0) {
        g_commands[end].cmd_ctrl = VDP1_CMDT_POLYGON;
    }
    for (i = 0; i < g_list.count; i++, q++, cmd++) {
        cmd->cmd_colr = g_colors[q->color];
        memcpy(cmd->cmd_vertices, q->v, sizeof q->v);
    }
    end = FIRST_QUAD + g_list.count;
    vdp1_cmdt_end_set(&g_commands[end]);

    vdp1_sync_wait();
    vdp1_sync_cmdt_put(g_commands, (uint16_t)(end + 1), 0);
    vdp1_sync_put_wait();
    g_plot_start = sat_time_now();
    vdp1_sync_render();
}

void sat_video_show(void)
{
    vdp1_sync();
}

uint32_t sat_video_plot_time(void)
{
    return g_plot_counts;
}
