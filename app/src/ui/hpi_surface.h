/* SPDX-License-Identifier: MIT */
#ifndef HPI_SURFACE_H
#define HPI_SURFACE_H

#include <lvgl.h>

#define MOVE_BG       0x000000
#define MOVE_PANEL    0x191C20
#define MOVE_INSET    0x0C0D0F
#define MOVE_LINE     0x454A51
#define MOVE_TEXT     0xF8F9FB
#define MOVE_MUTED    0xB6BEC8
#define MOVE_BLUE     0x009FF2
#define MOVE_PINK     0xFF8C82
#define MOVE_GREEN    0x68E4B5
#define MOVE_ORANGE   0xFFC868
#define MOVE_ON_BLUE  0xFFFFFF

#define MOVE_ICON_PERSON "\xEE\x9F\xBD"
#define MOVE_ICON_CHEVRON_LEFT "\xEE\x97\x8B"
#define MOVE_ICON_CHEVRON_RIGHT "\xEE\x97\x8C"
#define MOVE_ICON_CHECK "\xEE\x97\x8A"

LV_FONT_DECLARE(inter_move_112);
LV_FONT_DECLARE(inter_move_108);
LV_FONT_DECLARE(inter_move_29);
LV_FONT_DECLARE(inter_move_56);
LV_FONT_DECLARE(symbols_move_38);
LV_FONT_DECLARE(symbols_move_104);

lv_obj_t *move_page(void);
lv_obj_t *move_box(lv_obj_t *parent, int w, int h, int x, int y, int radius, uint32_t bg);
lv_obj_t *move_label(lv_obj_t *parent, const char *text, const lv_font_t *font,
                     uint32_t color, lv_align_t align, int x, int y);
lv_obj_t *move_button(lv_obj_t *parent, const char *text, const lv_font_t *font,
                      int w, int h, int x, int y, uint32_t fill, uint32_t ink,
                      lv_event_cb_t clicked, void *data);
lv_obj_t *move_list(lv_obj_t *parent, int w, int h, int top);
void move_screen_title(lv_obj_t *parent, const char *title);
void move_brightness(lv_obj_t *parent, int w, int h, int x, int y, lv_obj_t *readout);
void move_outline(lv_obj_t *object, int width, uint32_t color);
void move_rule(lv_obj_t *parent, int width, int x, int y);
void move_battery(lv_obj_t *parent, int x, int y);

#endif
