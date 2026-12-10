/* SPDX-License-Identifier: MIT */
#include <zephyr/kernel.h>
#include <lvgl.h>
#include <string.h>

#include "ble_module.h"
#include "hw_module.h"
#include "ui/hpi_r0_theme.h"
#include "ui/hpi_surface.h"
#include "ui/hpi_ui_subjects.h"
#include "ui/move_ui.h"

static int return_screen = SCR_HOME;
static lv_obj_t *confirmation;
static lv_timer_t *link_timer;

static void refresh_link(lv_timer_t *timer)
{
    lv_obj_t *label = lv_timer_get_user_data(timer);
    const char *next = hpi_ble_is_connected() ? "BLE linked" : "BLE ready";
    if (strcmp(lv_label_get_text(label), next) != 0) {
        lv_label_set_text(label, next);
    }
}

static void panel_deleted(lv_event_t *event)
{
    ARG_UNUSED(event);
    if (link_timer != NULL) {
        lv_timer_del(link_timer);
        link_timer = NULL;
    }
    confirmation = NULL;
}

static void close_confirmation(void)
{
    if (confirmation != NULL) {
        lv_obj_del(confirmation);
        confirmation = NULL;
    }
}

void gesture_down_scr_pulldown(void)
{
    if (confirmation != NULL) {
        close_confirmation();
        return;
    }
    hpi_load_scr_spl(return_screen, SCROLL_NONE, 0, 0, 0, 0);
}

static void close_panel(lv_event_t *event)
{
    ARG_UNUSED(event);
    gesture_down_scr_pulldown();
}

static void power_choice(lv_event_t *event)
{
    if (lv_event_get_user_data(event) != NULL) {
        hpi_hw_pmic_off();
    } else {
        close_confirmation();
    }
}

static void power_open(lv_event_t *event)
{
    if (confirmation != NULL) {
        return;
    }
    lv_obj_t *panel = lv_event_get_user_data(event);
    confirmation = move_box(panel, 390, 390, 0, 0, 0, 0x000000);
    lv_obj_add_flag(confirmation, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_opa(confirmation, LV_OPA_80, 0);
    lv_obj_t *card = move_box(confirmation, 282, 165, 0, 0, 26, MOVE_PANEL);
    move_label(card, "Power off?", &inter_move_29, MOVE_TEXT, LV_ALIGN_CENTER, 0, -31);
    move_button(card, "Cancel", &HPI_FONT_LABEL, 103, 49, -61, 31,
                MOVE_INSET, MOVE_TEXT, power_choice, NULL);
    move_button(card, "Power off", &HPI_FONT_LABEL, 115, 49, 59, 31,
                MOVE_PINK, MOVE_DARK_INK, power_choice, card);
}

static void aod_toggle(lv_event_t *event)
{
    lv_obj_t *button = lv_event_get_target(event);
    lv_obj_t *label = lv_obj_get_child(button, 0);
    hpi_v2_aod_set(!hpi_v2_aod_get());
    const bool on = hpi_v2_aod_get();
    lv_label_set_text(label, on ? "AOD on" : "AOD off");
    lv_obj_set_style_bg_color(button, lv_color_hex(on ? MOVE_ICE : MOVE_PANEL), 0);
    lv_obj_set_style_text_color(label, lv_color_hex(on ? MOVE_DARK_INK : MOVE_TEXT), 0);
}

static void open_panel_link(lv_event_t *event)
{
    int screen = (int)(intptr_t)lv_event_get_user_data(event);
    hpi_load_scr_spl(screen, SCROLL_NONE, SCR_SPL_PULLDOWN, 0, 0, 0);
}

void draw_scr_pulldown(enum scroll_dir dir, uint32_t arg1, uint32_t arg2,
                       uint32_t arg3, uint32_t arg4)
{
    ARG_UNUSED(arg2);
    ARG_UNUSED(arg3);
    ARG_UNUSED(arg4);
    if (arg1 > SCR_LIST_START && arg1 < SCR_LIST_END) {
        return_screen = arg1;
    }
    lv_obj_t *page = move_page();
    lv_obj_add_event_cb(page, panel_deleted, LV_EVENT_DELETE, NULL);
    move_screen_title(page, "Controls");

    move_label(page, SYM_BLUETOOTH, &HPI_FONT_ICON_MD, MOVE_ICE, LV_ALIGN_CENTER, -111, -81);
    lv_obj_t *link = move_label(page, "", &HPI_FONT_LABEL, MOVE_TEXT, LV_ALIGN_LEFT_MID, 102, -81);
    link_timer = lv_timer_create(refresh_link, 700, link);
    refresh_link(link_timer);
    lv_obj_t *battery_icon = move_label(page, SYM_BATT, &HPI_FONT_ICON, MOVE_ICE,
                                        LV_ALIGN_CENTER, 65, -81);
    hpi_ui_bind_batt_icon(battery_icon);
    lv_obj_t *battery = move_label(page, "", &HPI_FONT_LABEL, MOVE_TEXT,
                                   LV_ALIGN_CENTER, 105, -81);
    hpi_ui_bind_batt_pct(battery);

    lv_obj_t *light = move_box(page, 116, 174, -75, 31, 26, MOVE_PANEL);
    lv_obj_t *percent = move_label(light, "", &HPI_FONT_LABEL, MOVE_ICE, LV_ALIGN_CENTER, 0, -60);
    move_brightness(light, 14, 82, 0, 1, percent);
    move_label(light, "Light", &HPI_FONT_LABEL, MOVE_TEXT, LV_ALIGN_CENTER, 0, 60);

    const bool aod = hpi_v2_aod_get();
    move_button(page, aod ? "AOD on" : "AOD off", &HPI_FONT_LABEL,
                146, 51, 68, -31, aod ? MOVE_ICE : MOVE_PANEL,
                aod ? MOVE_DARK_INK : MOVE_TEXT, aod_toggle, NULL);
    move_button(page, "Faces", &HPI_FONT_LABEL, 146, 51, 68, 29,
                MOVE_PANEL, MOVE_TEXT, open_panel_link, (void *)(intptr_t)SCR_SPL_FACE_PICKER);
    move_button(page, "Settings", &HPI_FONT_LABEL, 146, 51, 68, 89,
                MOVE_BLUE, MOVE_DARK_INK, open_panel_link, (void *)(intptr_t)SCR_SPL_SETTINGS);

    move_button(page, "Close", &HPI_FONT_LABEL, 93, 41, -54, 142,
                MOVE_PANEL, MOVE_TEXT, close_panel, NULL);
    move_button(page, "Power", &HPI_FONT_LABEL, 93, 41, 54, 142,
                MOVE_INSET, MOVE_PINK, power_open, page);

    hpi_disp_set_curr_screen(SCR_SPL_PULLDOWN);
    hpi_show_screen(page, dir);
}
