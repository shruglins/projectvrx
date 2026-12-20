/* Project VRX on the Saturn (S4). Build and run: docs/saturn_build.md. */

#include <yaul.h>

#include "sat_check.h"
#include "sat_host.h"
#include "sat_time.h"

int main(void)
{
    dbgio_init();
    dbgio_dev_default_init(DBGIO_DEV_VDP2_ASYNC);
    dbgio_dev_font_load();
    sat_time_init();
    sat_host_init();

    sat_check_run();
    sat_host_done();

    while (true) {
        vdp2_sync();
        vdp2_sync_wait();
    }
}

void user_init(void)
{
    vdp2_tvmd_display_res_set(VDP2_TVMD_INTERLACE_NONE,
                              VDP2_TVMD_HORZ_NORMAL_A, VDP2_TVMD_VERT_224);
    vdp2_scrn_back_color_set(VDP2_VRAM_ADDR(3, 0x01FFFE),
                             RGB1555(1, 2, 3, 8));
    vdp2_tvmd_display_set();
}
