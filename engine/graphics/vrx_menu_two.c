/* The two players' own menu screens (D-TWO-2): the second car, and the
 * result of their race. See vrx_menu.h. */

#include <stdio.h>

#include "graphics/vrx_car_models.h"
#include "graphics/vrx_menu_build.h"
#include "graphics/vrx_palette.h"
#include "world/vrx_circuits.h"

enum { RESULT_AGAIN = 0, RESULT_MENU, RESULT_ITEMS };

void vrx_menu_set_two_players(vrx_menu *menu, int car2)
{
    menu->two_works = 1;
    menu->car2 = car2 >= 0 && car2 < VRX_CAR_MODEL_COUNT ? car2 : 0;
}

void vrx_menu_two_result(vrx_menu *menu, int place1, int place2, int cars)
{
    menu->two_players = 1;
    menu->place = (uint8_t)place1;
    menu->place2 = (uint8_t)place2;
    menu->cars = (uint8_t)cars;
    vrx_menu_go(menu, VRX_MENU_TWO_RESULT, RESULT_AGAIN);
}

/* The circuit last picked, or the first both cars may race. */
static int first_circuit(const vrx_menu *menu)
{
    int i;

    for (i = -1; i < VRX_CIRCUIT_COUNT; i++) {
        int c = i < 0 ? menu->circuit : i;

        if (vrx_circuit_allows_car(c, menu->car) &&
            vrx_circuit_allows_car(c, menu->car2)) {
            return c;
        }
    }
    return 0;
}

int vrx_menu_two_update(vrx_menu *menu, const vrx_menu_input *in)
{
    int result = menu->screen == VRX_MENU_TWO_RESULT;
    int count = result ? RESULT_ITEMS : VRX_CAR_MODEL_COUNT;
    int to = menu->cursor +
             (result ? in->down - in->up : in->right - in->left);

    if (to != menu->cursor && to >= 0 && to < count) {
        vrx_menu_go(menu, menu->screen, to);
        menu->frames = 0;
    }
    if (in->confirm) {
        menu->accepted = 1;
        menu->frames = 0;
        if (!result) {
            menu->car2 = menu->cursor;
            vrx_menu_go(menu, VRX_MENU_CIRCUIT, first_circuit(menu));
        } else if (menu->cursor == RESULT_AGAIN) {
            vrx_menu_go(menu, VRX_MENU_START, 0);
            return 1;
        } else {
            vrx_menu_go(menu, VRX_MENU_MAIN, VRX_MENU_TWO_PLAYERS);
        }
    } else if (in->back) {
        menu->frames = 0;
        if (result) {
            vrx_menu_go(menu, VRX_MENU_MAIN, VRX_MENU_TWO_PLAYERS);
        } else {
            vrx_menu_go(menu, VRX_MENU_CAR, menu->car);
        }
    }
    return 0;
}

void vrx_menu_two_layout(vrx_menu *menu, vrx_menu_builder *b, int w, int h,
                         int u)
{
    static const char *const label[RESULT_ITEMS] = { "RACE AGAIN",
                                                     "MAIN MENU" };
    int bw = w * 3 / 5, bh = 22 * u, y = h * 58 / 100, i;

    vrx_menu_text(b, w / 2, h * 8 / 100, u, VRX_COLOR_MENU_DIM,
                  vrx_menu_circuit_label(menu->circuit));
    vrx_menu_text(b, w / 2, h * 8 / 100 + 14 * u, 3 * u,
                  VRX_COLOR_MENU_YELLOW,
                  menu->place < menu->place2 ? "PLAYER 1 WINS"
                                             : "PLAYER 2 WINS");
    for (i = 0; i < 2; i++) {
        snprintf(menu->text[i], sizeof menu->text[i], "PLAYER %d: P%d OF %d",
                 i + 1, i == 0 ? menu->place : menu->place2, menu->cars);
        vrx_menu_text(b, w / 2, h * 33 / 100 + i * 20 * u, 2 * u,
                      VRX_COLOR_MENU_TEXT, menu->text[i]);
    }
    for (i = 0; i < RESULT_ITEMS; i++, y += bh + 8 * u) {
        int color = i == menu->cursor ? VRX_COLOR_MENU_YELLOW
                                      : VRX_COLOR_MENU_TEXT;

        vrx_menu_add(b, VRX_MENU_FILL, VRX_COLOR_MENU_PANEL, (w - bw) / 2, y,
                     bw, bh);
        vrx_menu_frame(b, i == menu->cursor ? VRX_COLOR_MENU_YELLOW
                                            : VRX_COLOR_MENU_BLACK,
                       (w - bw) / 2, y, bw, bh, 2 * u);
        vrx_menu_text(b, w / 2, y + 4 * u, 2 * u, color, label[i]);
    }
    vrx_menu_text(b, w / 2, h - 16 * u, u, VRX_COLOR_MENU_DIM,
                  "A / ENTER: SELECT    B / BACKSPACE: BACK");
}
