/* SPDX-License-Identifier: MIT */
#ifndef HPI_SURFACE_H
#define HPI_SURFACE_H

#include <lvgl.h>

#define MOVE_BG       0x050914
#define MOVE_PANEL    0x141F38
#define MOVE_INSET    0x0C1529
#define MOVE_LINE     0x293854
#define MOVE_TEXT     0xF4F5ED
#define MOVE_MUTED    0xADBAD0
#define MOVE_ICE      0x9DF4E7
#define MOVE_BLUE     0xA7B8FF
#define MOVE_PINK     0xFF8DA4
#define MOVE_GREEN    0xB8EB82
#define MOVE_ORANGE   0xFFC47F
#define MOVE_DARK_INK 0x111A2D

LV_FONT_DECLARE(saira_move_122);
LV_FONT_DECLARE(inter_move_29);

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

#endif
