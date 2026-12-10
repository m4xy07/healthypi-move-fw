/* SPDX-License-Identifier: MIT */
#include <zephyr/kernel.h>
#include <lvgl.h>

#include "hpi_watch_faces.h"
#include "ui/hpi_r0_theme.h"
#include "ui/move_ui.h"

static int picker_back;

void gesture_down_scr_face_picker(void)
{
    hpi_load_scr_spl(picker_back, SCROLL_DOWN, 0, 0, 0, 0);
}

void gesture_down_scr_metrics(void)
{
    hpi_load_scr_spl(SCR_HOME, SCROLL_DOWN, 0, 0, 0, 0);
}

static lv_obj_t *menu_button(lv_obj_t *parent, const char *text, int x, int y,
                             int width, uint32_t text_color, uint32_t fill)
{
    lv_obj_t *button = lv_obj_create(parent);
    lv_obj_remove_style_all(button);
    lv_obj_set_size(button, width, 47);
    lv_obj_align(button, LV_ALIGN_CENTER, x, y);
    lv_obj_clear_flag(button, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(button, 17, 0);
    lv_obj_set_style_bg_color(button, lv_color_hex(fill), 0);
    lv_obj_set_style_bg_opa(button, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(button, lv_color_hex(0x34414C), LV_STATE_PRESSED);
    lv_obj_t *label = lv_label_create(button);
    lv_label_set_text(label, text);
    lv_obj_set_style_text_font(label, &HPI_FONT_LABEL, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(text_color), 0);
    lv_obj_center(label);
    return button;
}

static void menu_back(lv_event_t *event)
{
    if (lv_event_get_user_data(event) != NULL) {
        gesture_down_scr_face_picker();
    } else {
        gesture_down_scr_metrics();
    }
}

static lv_obj_t *menu_screen(bool faces)
{
    lv_obj_t *screen = lv_obj_create(NULL);
    lv_obj_clear_flag(screen, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(screen, lv_color_hex(0x080C10), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
    lv_obj_t *back = menu_button(screen, faces ? "< Watch faces" : "< Metrics",
                                 0, -132, 164, V2_VALUE, 0x1D252D);
    lv_obj_add_event_cb(back, menu_back, LV_EVENT_CLICKED, faces ? screen : NULL);
    return screen;
}

static void pick_face(lv_event_t *event)
{
    lv_obj_t *button = lv_event_get_target(event);
    int face = (int)(intptr_t)lv_obj_get_user_data(button);
    lv_obj_t *message = lv_event_get_user_data(event);
    if (hpi_v2_face_set(face) != 0) {
        lv_label_set_text(message, "Could not save");
        return;
    }
    hpi_load_scr_spl(SCR_HOME, SCROLL_DOWN, 0, 0, 0, 0);
}

void draw_scr_face_picker(enum scroll_dir dir, uint32_t back, uint32_t a2,
                          uint32_t a3, uint32_t a4)
{
    ARG_UNUSED(a2);
    ARG_UNUSED(a3);
    ARG_UNUSED(a4);
    picker_back = back == SCR_SPL_SETTINGS ? SCR_SPL_SETTINGS : SCR_HOME;
    lv_obj_t *screen = menu_screen(true);
    lv_obj_t *message = lv_label_create(screen);
    lv_label_set_text(message, "");
    lv_obj_align(message, LV_ALIGN_CENTER, 0, 138);
    lv_obj_set_style_text_font(message, &HPI_FONT_LABEL, 0);
    lv_obj_set_style_text_color(message, lv_color_hex(R0_WARNING), 0);
    const int selected = hpi_v2_face_get();
    for (int face = 0; face < HPI_FACE_COUNT; face++) {
        const bool active = face == selected;
        lv_obj_t *button = menu_button(screen, hpi_face_name(face),
                                       face % 2 ? 71 : -71, -77 + (face / 2) * 55,
                                       132, active ? 0xFFFFFF : V2_VALUE,
                                       active ? 0x3D5061 : 0x152029);
        lv_obj_set_user_data(button, (void *)(intptr_t)face);
        lv_obj_add_event_cb(button, pick_face, LV_EVENT_CLICKED, message);
    }
    hpi_disp_set_curr_screen(SCR_SPL_FACE_PICKER);
    hpi_show_screen(screen, dir);
}

static void open_metric(lv_event_t *event)
{
    int metric = (int)(intptr_t)lv_event_get_user_data(event);
    hpi_load_scr_spl(metric, SCROLL_NONE, 0, 0, 0, 0);
}

void draw_scr_metrics(enum scroll_dir dir, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t a4)
{
    ARG_UNUSED(a1);
    ARG_UNUSED(a2);
    ARG_UNUSED(a3);
    ARG_UNUSED(a4);
    static const struct {
        const char *label;
        int screen;
        uint32_t color;
    } entries[] = {
        {"Heart rate", SCR_HR, 0xFF8EAB}, {"ECG", SCR_ECG, 0xFF8EAB},
        {"SpO2", SCR_SPO2, 0x8FD8F1}, {"BP trend", SCR_BPT, 0x8FD8F1},
        {"Skin temp", SCR_TEMP, 0xF4A076}, {"Activity", SCR_ACTIVITY, 0x66DC9D},
        {"HRV", SCR_HRV, 0xBFADFF}, {"EDA", SCR_GSR, 0x6DDACB},
    };
    lv_obj_t *screen = menu_screen(false);
    for (size_t i = 0; i < ARRAY_SIZE(entries); i++) {
        lv_obj_t *button = menu_button(screen, entries[i].label, i % 2 ? 71 : -71,
                                       -77 + (int)(i / 2) * 55, 132,
                                       entries[i].color, 0x152029);
        lv_obj_add_event_cb(button, open_metric, LV_EVENT_CLICKED,
                            (void *)(intptr_t)entries[i].screen);
    }
    hpi_disp_set_curr_screen(SCR_SPL_METRICS);
    hpi_show_screen(screen, dir);
}
