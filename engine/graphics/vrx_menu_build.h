#ifndef VRX_GRAPHICS_VRX_MENU_BUILD_H
#define VRX_GRAPHICS_VRX_MENU_BUILD_H

/* Inside the menus only (vrx_menu.c, vrx_menu_career.c): adding draw items,
 * and the career screens' part of the update and the layout (D-CRR-4). */

#include "graphics/vrx_menu.h"

#define VRX_MENU_CAR_YAW ((fx_turn)40960) /* 0.625 turn: lit side */
#define VRX_MENU_CAR_SPIN 182             /* per tick: one turn in 6 s */

typedef struct vrx_menu_builder {
    vrx_menu_draw *out;
    int count;
} vrx_menu_builder;

vrx_menu_draw *vrx_menu_add(vrx_menu_builder *b, int kind, int color, int x,
                            int y, int w, int h);
int vrx_menu_text_width(const char *text, int scale);
/* Text centred on column cx. */
void vrx_menu_text(vrx_menu_builder *b, int cx, int y, int scale, int color,
                   const char *s);
void vrx_menu_frame(vrx_menu_builder *b, int color, int x, int y, int w,
                    int h, int thick);
/* Upper case name of a circuit. */
const char *vrx_menu_circuit_label(int circuit);
/* The same with REVERSED behind it when raced that way (D-REV-4). */
const char *vrx_menu_course_label(int circuit, int reversed);
/* "ARCADE" or "TIME TRIAL": whose screens these are. */
const char *vrx_menu_mode_label(const vrx_menu *menu);

/* Another screen or cursor: the backend redraws the words. */
void vrx_menu_go(vrx_menu *menu, int screen, int cursor);

/* OPTIONS picked on the main screen. */
void vrx_menu_options_enter(vrx_menu *menu);
/* CAREER picked on the main screen. */
void vrx_menu_career_enter(vrx_menu *menu);
/* One frame of a career screen; 1 when the race starts. */
int vrx_menu_career_update(vrx_menu *menu, const vrx_menu_input *in);
void vrx_menu_career_layout(vrx_menu *menu, vrx_menu_builder *b, int w,
                            int h, int u);

/* RECORDS picked on the main screen; vrx_menu_records.c (D-REC-3). */
void vrx_menu_records_enter(vrx_menu *menu);
/* One frame of the records or the name screen, and their layout. */
void vrx_menu_records_update(vrx_menu *menu, const vrx_menu_input *in);
void vrx_menu_records_layout(vrx_menu *menu, vrx_menu_builder *b, int w,
                             int h, int u);
/* The two players' own screens (vrx_menu_two.c). */
int vrx_menu_two_update(vrx_menu *menu, const vrx_menu_input *in);
void vrx_menu_two_layout(vrx_menu *menu, vrx_menu_builder *b, int w, int h,
                         int u);

#endif /* VRX_GRAPHICS_VRX_MENU_BUILD_H */
