/* SPDX-License-Identifier: MIT */
#include <zephyr/kernel.h>
#include <lvgl.h>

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
    lv_obj_t *control = lv_timer_get_user_data(timer);
    uint32_t ink = hpi_ble_is_connected() ? MOVE_BLUE : MOVE_MUTED;
    lv_color_t color = lv_color_hex(ink);
    if (!lv_color_eq(lv_obj_get_style_border_color(control, 0), color)) {
        lv_obj_set_style_border_color(control, color, 0);
        lv_obj_set_style_text_color(lv_obj_get_child(control, 0), color, 0);
    }
}

static void panel_deleted(lv_event_t *event)
{
    ARG_UNUSED(event);
    if (link_timer != NULL) {
        lv_timer_del(link_timer);
        link_timer = NULL;
    }
}

static void power_deleted(lv_event_t *event)
{
    ARG_UNUSED(event);
    confirmation = NULL;
}

bool hpi_power_dialog_close(void)
{
    if (confirmation == NULL) {
        return false;
    }
    lv_obj_del(confirmation);
    return true;
}

void gesture_down_scr_pulldown(void)
{
    hpi_load_scr_spl(return_screen, SCROLL_NONE, 0, 0, 0, 0);
}

static void power_choice(lv_event_t *event)
{
    if (lv_event_get_user_data(event) != NULL) {
        hpi_hw_pmic_off();
    } else {
        hpi_power_dialog_close();
    }
}

void hpi_power_dialog_open(void)
{
    if (confirmation != NULL) {
        return;
    }
    confirmation = move_box(lv_screen_active(), 390, 390, 0, 0, 0, MOVE_BG);
    lv_obj_add_flag(confirmation, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_opa(confirmation, LV_OPA_90, 0);
    lv_obj_add_event_cb(confirmation, power_deleted, LV_EVENT_DELETE, NULL);
    lv_obj_t *card = move_box(confirmation, 282, 165, 0, 0, 26, MOVE_PANEL);
    move_label(card, "Power off?", &inter_move_29, MOVE_TEXT, LV_ALIGN_CENTER, 0, -31);
    lv_obj_t *no = move_button(card, "Cancel", &HPI_FONT_LABEL, 103, 49, -61, 31,
                               MOVE_BG, MOVE_TEXT, power_choice, NULL);
    move_outline(no, 2, MOVE_MUTED);
    move_button(card, "Power off", &HPI_FONT_LABEL, 115, 49, 59, 31,
                MOVE_PINK, MOVE_BG, power_choice, card);
}

static void open_settings(lv_event_t *event)
{
    uint32_t area = (uint32_t)(uintptr_t)lv_event_get_user_data(event);
    hpi_load_scr_spl(SCR_SPL_SETTINGS, SCROLL_NONE, SCR_SPL_PULLDOWN, area, 0, 0);
}

static lv_obj_t *circle(lv_obj_t *page, const char *icon, int x, uint32_t section)
{
    lv_obj_t *button = move_button(page, icon, &symbols_move_38, 83, 83, x, -45,
                                   MOVE_BG, MOVE_TEXT, open_settings, (void *)(uintptr_t)section);
    move_outline(button, 4, MOVE_MUTED);
    return button;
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

    lv_obj_t *link = circle(page, SYM_BLUETOOTH, -107, MOVE_SET_DEVICE);
    circle(page, SYM_SCHEDULE, 0, MOVE_SET_AOD);
    circle(page, SYM_SETTINGS, 107, MOVE_SET_ROOT);
    link_timer = lv_timer_create(refresh_link, 700, link);
    refresh_link(link_timer);

    move_label(page, SYM_BRIGHT_HI, &symbols_move_38, MOVE_TEXT, LV_ALIGN_CENTER, -128, 49);
    move_brightness(page, 229, 23, 33, 49, NULL);

    move_battery(page, -32, 118);
    lv_obj_t *battery = move_label(page, "--%", &inter_move_29, MOVE_TEXT,
                                   LV_ALIGN_CENTER, 43, 118);
    hpi_ui_bind_batt_pct(battery);

    hpi_disp_set_curr_screen(SCR_SPL_PULLDOWN);
    hpi_show_screen(page, dir);
}
