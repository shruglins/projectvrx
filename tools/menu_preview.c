/* Probe (2026-12-20, pre-race menus, D-MENU-3): writes the PC pictures of
 * the menu screens to BMP files, for the owner's look and before/after
 * pictures. Not part of the build or the tests. Build it like vrx_tests,
 * against the vrx_core and vrx_render sources (see camera_preview.c).
 * Usage: menu_preview out_prefix
 * Writes <prefix>_main.bmp, _car.bmp, _car2.bmp (second car selected and
 * turned), _circuit.bmp, _circuit2.bmp. */
#include <stdio.h>
#include <string.h>

#include "graphics/vrx_menu.h"
#include "graphics/vrx_menu_render.h"
#include "graphics/vrx_render.h"

static uint8_t fb[VRX_RENDER_WIDTH * VRX_RENDER_HEIGHT * 3];

static void put32(FILE *f, unsigned v)
{
    fputc(v & 255, f); fputc(v >> 8 & 255, f);
    fputc(v >> 16 & 255, f); fputc(v >> 24 & 255, f);
}

static void save(const char *prefix, const char *name)
{
    char path[512];
    unsigned row = VRX_RENDER_WIDTH * 3, size = row * VRX_RENDER_HEIGHT;
    FILE *f;
    int x, y;

    snprintf(path, sizeof path, "%s_%s.bmp", prefix, name);
    f = fopen(path, "wb");
    if (f == NULL) { perror(path); return; }
    fputc('B', f); fputc('M', f); put32(f, 54 + size); put32(f, 0);
    put32(f, 54); put32(f, 40); put32(f, VRX_RENDER_WIDTH);
    put32(f, VRX_RENDER_HEIGHT); put32(f, 1 | 24 << 16); put32(f, 0);
    put32(f, size); put32(f, 2835); put32(f, 2835); put32(f, 0);
    put32(f, 0);
    for (y = VRX_RENDER_HEIGHT - 1; y >= 0; y--) {
        for (x = 0; x < VRX_RENDER_WIDTH; x++) {
            const uint8_t *p = &fb[(y * VRX_RENDER_WIDTH + x) * 3];
            fputc(p[2], f); fputc(p[1], f); fputc(p[0], f);
        }
    }
    fclose(f);
    printf("%s\n", path);
}

static void press(vrx_menu *m, int what)
{
    vrx_menu_input in;
    memset(&in, 0, sizeof in);
    if (what == 'r') in.right = 1;
    if (what == 'd') in.down = 1;
    if (what == 'a') in.confirm = 1;
    vrx_menu_update(m, &in);
}

int main(int argc, char **argv)
{
    const char *prefix = argc > 1 ? argv[1] : "menu";
    vrx_menu m;
    int i;

    vrx_render_init(NULL);
    vrx_menu_init(&m, 0, 0);
    vrx_menu_render(&m, fb); save(prefix, "main");
    press(&m, 'd'); /* career is not available: stays on arcade */
    press(&m, 'a');
    vrx_menu_render(&m, fb); save(prefix, "car");
    press(&m, 'r');
    for (i = 0; i < 40; i++) press(&m, 0);
    vrx_menu_render(&m, fb); save(prefix, "car2");
    press(&m, 'r');
    vrx_menu_render(&m, fb); save(prefix, "car3");
    press(&m, 'a');
    vrx_menu_render(&m, fb); save(prefix, "circuit");
    press(&m, 'r');
    press(&m, 'r'); /* the empty third square cannot be selected */
    vrx_menu_render(&m, fb); save(prefix, "circuit2");
    press(&m, 'a');
    printf("start: %d car %d circuit %d\n", m.screen == VRX_MENU_START,
           m.car, m.circuit);
    return 0;
}
