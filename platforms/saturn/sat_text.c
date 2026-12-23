/* Words as quads. See sat_text.h. */

#include "sat_text.h"

#include <string.h>

#include "graphics/vrx_font.h"

void sat_text_rect(vrx_quad_list *list, int x, int y, int w, int h,
                   int color)
{
    int s = vrx_quads_double ? 2 : 1;
    int x1 = (x + w) * s - 1, y1 = (y + h) * s - 1;
    vrx_quad *q;

    x *= s;
    y *= s;
    if (w <= 0 || h <= 0 || x1 < 0 || x >= VRX_QUADS_WIDTH * s) {
        return;
    }
    if (list->count >= list->capacity) {
        list->dropped++;
        return;
    }
    q = &list->quads[list->count++];
    q->v[0][0] = q->v[3][0] = (int16_t)x;
    q->v[1][0] = q->v[2][0] = (int16_t)x1;
    q->v[0][1] = q->v[1][1] = (int16_t)y;
    q->v[2][1] = q->v[3][1] = (int16_t)y1;
    q->color = VRX_COLOR_WORD(color, 0);
    q->light = 0xFFFF; /* at night too */
}

int sat_text_width(const char *text, int scale)
{
    return ((int)strlen(text) * VRX_FONT_CELL_W - 1) * scale;
}

static void words(vrx_quad_list *list, int x, int y, int scale, int color,
                  const char *text)
{
    for (; *text != '\0'; text++, x += VRX_FONT_CELL_W * scale) {
        const uint8_t *columns = vrx_font_glyph(*text);
        int col, row, end;

        /* A run of lit points, across or down, is one quad. */
        for (col = 0; col < 5; col++) {
            for (row = 0; row < 7; row = end + 1) {
                for (end = row; end < 7 && (columns[col] & (1u << end));
                     end++) {
                }
                sat_text_rect(list, x + col * scale, y + row * scale, scale,
                              (end - row) * scale, color);
            }
        }
    }
}

void sat_text_quads(vrx_quad_list *list, int cx, int y, int scale, int color,
                    const char *text)
{
    int x = cx - sat_text_width(text, scale) / 2;
    int shadow = scale > 3 ? scale / 2 : 1;

    words(list, x + shadow, y + shadow, scale, VRX_COLOR_MENU_BLACK, text);
    words(list, x, y, scale, color, text);
}
