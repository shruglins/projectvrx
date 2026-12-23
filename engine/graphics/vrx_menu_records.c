/* The records and the name entry screens (D-REC-3). See vrx_menu.h. */

#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "graphics/vrx_car_models.h"
#include "graphics/vrx_hud_values.h"
#include "graphics/vrx_menu_build.h"
#include "graphics/vrx_palette.h"

#define TEXT_SIZE sizeof((vrx_menu *)0)->text[0]

static const char *const g_list_label[VRX_RECORD_LISTS] = { "BEST LAP",
                                                             "RACE TIME" };

/* ---- Update ------------------------------------------------------------ */

void vrx_menu_set_records(vrx_menu *menu, vrx_records *records)
{
    menu->records = records;
}

void vrx_menu_records_enter(vrx_menu *menu)
{
    menu->records_mode = VRX_RECORD_ARCADE;
    vrx_menu_go(menu, VRX_MENU_RECORDS_LIST, menu->circuit);
}

void vrx_menu_enter_name(vrx_menu *menu, const vrx_records_new *made)
{
    if (menu->records == NULL ||
        (made->place[VRX_RECORD_LAP] == 0 &&
         made->place[VRX_RECORD_RACE] == 0)) {
        return;
    }
    menu->made = *made;
    menu->screen_after = (uint8_t)menu->screen;
    menu->cursor_after = (uint8_t)menu->cursor;
    memcpy(menu->name, menu->records->last_name, sizeof menu->name);
    vrx_menu_go(menu, VRX_MENU_NAME, 0);
}

/* The next course; the reversed ones only once they have a time. */
static int next_course(const vrx_menu *menu, int course, int step)
{
    do {
        course = (course + VRX_RECORD_COURSES + step) % VRX_RECORD_COURSES;
    } while (course >= VRX_CIRCUIT_COUNT &&
             !vrx_records_any(menu->records, course));
    return course;
}

static void name_update(vrx_menu *menu, const vrx_menu_input *in)
{
    int step = in->up - in->down;
    int to = menu->cursor + in->right - (in->left || in->back);

    if (in->confirm) {
        menu->accepted = 1;
        vrx_records_rename(menu->records, &menu->made, menu->name);
        menu->record_changes++;
        vrx_menu_go(menu, menu->screen_after, menu->cursor_after);
    } else if (step != 0) {
        menu->name[menu->cursor] =
            vrx_records_letter(menu->name[menu->cursor], step);
        menu->accepted = 1; /* a sound for every letter */
        menu->changes++;
    } else if (to != menu->cursor && to >= 0 && to < VRX_RECORD_NAME) {
        vrx_menu_go(menu, VRX_MENU_NAME, to);
    }
}

void vrx_menu_records_update(vrx_menu *menu, const vrx_menu_input *in)
{
    if (menu->screen == VRX_MENU_NAME) {
        name_update(menu, in);
    } else if (in->back || in->confirm) {
        menu->accepted = in->confirm;
        vrx_menu_go(menu, VRX_MENU_MAIN, VRX_MENU_RECORDS);
    } else if (in->left || in->right) {
        vrx_menu_go(menu, VRX_MENU_RECORDS_LIST,
                    next_course(menu, menu->cursor, in->right ? 1 : -1));
    } else if (in->up || in->down) {
        menu->records_mode ^= 1;
        menu->accepted = 1;
        menu->changes++;
    }
}

/* ---- Layout ------------------------------------------------------------ */

static void text_left(vrx_menu_builder *b, int x, int y, int scale, int color,
                      const char *s)
{
    vrx_menu_text(b, x + vrx_menu_text_width(s, scale) / 2, y, scale, color,
                  s);
}

static void course_text(int course, char *out, size_t size)
{
    snprintf(out, size, "%s%s",
             vrx_menu_circuit_label(course % VRX_CIRCUIT_COUNT),
             course >= VRX_CIRCUIT_COUNT ? " REVERSED" : "");
}

static void layout_records(vrx_menu *menu, vrx_menu_builder *b, int w, int h,
                           int u)
{
    int x = w * 38 / 100, y = h * 21 / 100, side = w * 27 / 100, i, list;
    int career = menu->records_mode == VRX_RECORD_CAREER, words = 0;
    vrx_menu_draw *d;
    char *s = menu->text[words++];

    vrx_menu_text(b, w / 2, h * 5 / 100, u, VRX_COLOR_MENU_DIM, "RECORDS");
    course_text(menu->cursor, s, TEXT_SIZE);
    vrx_menu_text(b, w / 2, h * 5 / 100 + 11 * u, 2 * u, VRX_COLOR_MENU_TEXT,
                  s);
    vrx_menu_add(b, VRX_MENU_FILL, VRX_COLOR_MENU_PANEL, w * 6 / 100, y, side,
                 side);
    d = vrx_menu_add(b, VRX_MENU_TRACK, VRX_COLOR_MENU_TRACK,
                     w * 6 / 100 + side / 8, y + side / 8, side * 3 / 4,
                     side * 3 / 4);
    if (d != NULL) {
        d->id = (int16_t)(menu->cursor % VRX_CIRCUIT_COUNT);
        d->thick = (uint8_t)(u < 2 ? 2 : u + 1);
    }
    vrx_menu_frame(b, VRX_COLOR_MENU_BLACK, w * 6 / 100, y, side, side, 2 * u);
    vrx_menu_text(b, w * 6 / 100 + side / 2, y + side + 10 * u, 2 * u,
                  VRX_COLOR_MENU_YELLOW, career ? "CAREER" : "ARCADE");
    for (list = 0; list < VRX_RECORD_LISTS; list++) {
        const vrx_record *e =
            menu->records->entry[menu->records_mode][menu->cursor][list];

        text_left(b, x, y, u, VRX_COLOR_MENU_YELLOW, g_list_label[list]);
        for (i = 0; i < VRX_RECORD_PLACES; i++) {
            char time[16];

            y += 13 * u;
            s = menu->text[words++];
            if (e[i].ticks == 0) {
                snprintf(s, TEXT_SIZE, "%d -----  -:--.--", i + 1);
            } else {
                vrx_hud_format_time(e[i].ticks, time, (int)sizeof time);
                snprintf(s, TEXT_SIZE, "%d %s %8s %s", i + 1, e[i].name, time,
                         vrx_car_model_name(e[i].car));
            }
            text_left(b, x, y, u, e[i].ticks == 0 ? VRX_COLOR_MENU_DIM
                                                  : VRX_COLOR_MENU_TEXT, s);
        }
        y += 17 * u;
    }
    vrx_menu_text(b, w / 2, h - 12 * u, u, VRX_COLOR_MENU_DIM,
                  "LEFT/RIGHT: CIRCUIT  UP/DOWN: ARCADE, CAREER");
}

static void layout_name(vrx_menu *menu, vrx_menu_builder *b, int w, int h,
                        int u)
{
    int cell = 34 * u, x0 = (w - VRX_RECORD_NAME * cell) / 2;
    int y = h * 30 / 100, words = 0, i, list;
    char *s = menu->text[words++];

    course_text(menu->made.course, s, TEXT_SIZE);
    vrx_menu_text(b, w / 2, h * 5 / 100, u, VRX_COLOR_MENU_DIM, s);
    vrx_menu_text(b, w / 2, h * 5 / 100 + 11 * u, 2 * u, VRX_COLOR_MENU_TEXT,
                  "NEW RECORD");
    for (list = 0; list < VRX_RECORD_LISTS; list++) {
        int place = menu->made.place[list];
        char time[16];

        if (place == 0) {
            continue;
        }
        s = menu->text[words++];
        vrx_hud_format_time(menu->records
                      ->entry[menu->made.mode][menu->made.course][list]
                             [place - 1].ticks,
                  time, (int)sizeof time);
        snprintf(s, TEXT_SIZE, "%s  %s  P%d", g_list_label[list], time, place);
        vrx_menu_text(b, w / 2, y, u, VRX_COLOR_MENU_YELLOW, s);
        y += 13 * u;
    }
    y = h * 48 / 100;
    for (i = 0; i < VRX_RECORD_NAME; i++) {
        int x = x0 + i * cell + 2 * u, selected = i == menu->cursor;

        s = menu->text[words++];
        s[0] = menu->name[i];
        s[1] = '\0';
        vrx_menu_add(b, VRX_MENU_FILL, VRX_COLOR_MENU_PANEL, x, y,
                     cell - 4 * u, 40 * u);
        vrx_menu_frame(b, selected ? VRX_COLOR_MENU_YELLOW
                                   : VRX_COLOR_MENU_BLACK,
                       x, y, cell - 4 * u, 40 * u, 2 * u);
        vrx_menu_text(b, x0 + i * cell + cell / 2, y + 6 * u, 4 * u,
                      selected ? VRX_COLOR_MENU_YELLOW : VRX_COLOR_MENU_TEXT,
                      s);
    }
    vrx_menu_text(b, w / 2, h - 28 * u, u, VRX_COLOR_MENU_DIM,
                  "UP/DOWN: LETTER   LEFT/RIGHT: MOVE");
    vrx_menu_text(b, w / 2, h - 16 * u, u, VRX_COLOR_MENU_DIM,
                  "A / ENTER: DONE");
}

void vrx_menu_records_layout(vrx_menu *menu, vrx_menu_builder *b, int w,
                             int h, int u)
{
    if (menu->records == NULL) {
        return;
    }
    if (menu->screen == VRX_MENU_NAME) {
        layout_name(menu, b, w, h, u);
    } else {
        layout_records(menu, b, w, h, u);
    }
}
