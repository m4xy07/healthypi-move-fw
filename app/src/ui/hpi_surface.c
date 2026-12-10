/* SPDX-License-Identifier: MIT */
#include "ui/hpi_surface.h"
#include "ui/hpi_r0_theme.h"
#include "ui/hpi_ui_subjects.h"
#include "ui/move_ui.h"

lv_obj_t *move_page(void)
{
    lv_obj_t *page = lv_obj_create(NULL);
    lv_obj_remove_style_all(page);
    lv_obj_remove_flag(page, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(page, lv_color_hex(MOVE_BG), 0);
    lv_obj_set_style_bg_opa(page, LV_OPA_COVER, 0);
    return page;
}

lv_obj_t *move_box(lv_obj_t *parent, int w, int h, int x, int y, int radius, uint32_t bg)
{
    lv_obj_t *box = lv_obj_create(parent);
    lv_obj_remove_style_all(box);
    lv_obj_remove_flag(box, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(box, w, h);
    lv_obj_align(box, LV_ALIGN_CENTER, x, y);
    lv_obj_set_style_radius(box, radius, 0);
    lv_obj_set_style_bg_color(box, lv_color_hex(bg), 0);
    lv_obj_set_style_bg_opa(box, LV_OPA_COVER, 0);
    return box;
}

lv_obj_t *move_label(lv_obj_t *parent, const char *text, const lv_font_t *font,
                     uint32_t color, lv_align_t align, int x, int y)
{
    lv_obj_t *label = lv_label_create(parent);
    lv_label_set_text(label, text);
    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
    lv_obj_align(label, align, x, y);
    return label;
}

lv_obj_t *move_button(lv_obj_t *parent, const char *text, const lv_font_t *font,
                      int w, int h, int x, int y, uint32_t fill, uint32_t ink,
                      lv_event_cb_t clicked, void *data)
{
    lv_obj_t *button = move_box(parent, w, h, x, y, LV_RADIUS_CIRCLE, fill);
    lv_obj_add_flag(button, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_color(button, lv_color_hex(fill == MOVE_BLUE ? 0x0874A9 : MOVE_PANEL), LV_STATE_PRESSED);
    lv_obj_add_event_cb(button, clicked, LV_EVENT_CLICKED, data);
    if (text != NULL) {
        move_label(button, text, font, ink, LV_ALIGN_CENTER, 0, 0);
    }
    return button;
}

lv_obj_t *move_list(lv_obj_t *parent, int w, int h, int top)
{
    lv_obj_t *list = lv_obj_create(parent);
    lv_obj_remove_style_all(list);
    lv_obj_set_size(list, w, h);
    lv_obj_align(list, LV_ALIGN_TOP_MID, 0, top);
    lv_obj_set_scroll_dir(list, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(list, LV_SCROLLBAR_MODE_ACTIVE);
    lv_obj_remove_flag(list, LV_OBJ_FLAG_SCROLL_ELASTIC | LV_OBJ_FLAG_SCROLL_MOMENTUM);
    lv_obj_set_style_bg_color(list, lv_color_hex(MOVE_MUTED), LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_opa(list, LV_OPA_60, LV_PART_SCROLLBAR);
    lv_obj_set_style_width(list, 3, LV_PART_SCROLLBAR);
    lv_obj_set_style_pad_right(list, 2, LV_PART_SCROLLBAR);
    lv_obj_set_style_pad_row(list, 4, 0);
    lv_obj_set_flex_flow(list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(list, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    return list;
}

void move_screen_title(lv_obj_t *parent, const char *title)
{
    move_label(parent, title, &inter_move_29, MOVE_TEXT, LV_ALIGN_TOP_MID, 0, 32);
}

void move_outline(lv_obj_t *object, int width, uint32_t color)
{
    lv_obj_set_style_border_width(object, width, 0);
    lv_obj_set_style_border_color(object, lv_color_hex(color), 0);
}

void move_rule(lv_obj_t *parent, int width, int x, int y)
{
    move_box(parent, width, 2, x, y, 1, MOVE_LINE);
}

static void battery_fill_changed(lv_observer_t *observer, lv_subject_t *subject)
{
    lv_obj_t *fill = lv_observer_get_target_obj(observer);
    int level = LV_CLAMP(0, lv_subject_get_int(subject), 100);
    lv_obj_set_width(fill, 30 * level / 100);
}

void move_battery(lv_obj_t *parent, int x, int y)
{
    lv_obj_t *shell = move_box(parent, 40, 22, x, y, 4, MOVE_BG);
    move_outline(shell, 3, MOVE_TEXT);
    move_box(parent, 4, 10, x + 22, y, 1, MOVE_TEXT);
    lv_obj_t *fill = move_box(shell, 30, 12, 0, 0, 1, MOVE_TEXT);
    lv_obj_align(fill, LV_ALIGN_LEFT_MID, 2, 0);
    lv_subject_add_observer_obj(&subj_batt, battery_fill_changed, fill, NULL);
}

static void brightness_changed(lv_event_t *event)
{
    lv_obj_t *slider = lv_event_get_target(event);
    int level = lv_slider_get_value(slider);
    if (lv_event_get_code(event) == LV_EVENT_VALUE_CHANGED) {
        hpi_disp_preview_brightness(level);
        lv_obj_t *readout = lv_event_get_user_data(event);
        if (readout != NULL) {
            lv_label_set_text_fmt(readout, "%d%%", level);
        }
    } else {
        hpi_disp_set_brightness(level);
    }
}

void move_brightness(lv_obj_t *parent, int w, int h, int x, int y, lv_obj_t *readout)
{
    lv_obj_t *slider = lv_slider_create(parent);
    lv_obj_set_size(slider, w, h);
    lv_obj_align(slider, LV_ALIGN_CENTER, x, y);
    lv_slider_set_range(slider, 5, 100);
    lv_slider_set_value(slider, hpi_disp_get_brightness(), LV_ANIM_OFF);
    if (readout != NULL) {
        lv_label_set_text_fmt(readout, "%d%%", hpi_disp_get_brightness());
    }
    lv_obj_remove_flag(slider, LV_OBJ_FLAG_GESTURE_BUBBLE);
    lv_obj_set_ext_click_area(slider, 9);
    lv_obj_set_style_bg_color(slider, lv_color_hex(MOVE_LINE), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(slider, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_bg_color(slider, lv_color_hex(MOVE_BLUE), LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(slider, lv_color_hex(MOVE_TEXT), LV_PART_KNOB);
    lv_obj_set_style_pad_all(slider, 2, LV_PART_KNOB);
    lv_obj_add_event_cb(slider, brightness_changed, LV_EVENT_VALUE_CHANGED, readout);
    lv_obj_add_event_cb(slider, brightness_changed, LV_EVENT_RELEASED, readout);
    lv_obj_add_event_cb(slider, brightness_changed, LV_EVENT_PRESS_LOST, readout);
}
