/* SPDX-License-Identifier: MIT */

#include <zephyr/kernel.h>
#include <lvgl.h>
#include <app_version.h>

#include "ui/move_ui.h"
#include "ui/hpi_r0_theme.h"
#include "ui/hpi_surface.h"
#include "ui/hpi_ui_subjects.h"
#include "hpi_user_settings_api.h"
#include "hpi_watch_faces.h"
#include "ble_module.h"
#include "hpi_storage_migrate.h"

static int settings_return = SCR_HOME;
static enum move_settings_page settings_page;

static void open_settings(enum move_settings_page page)
{
    hpi_load_scr_spl(SCR_SPL_SETTINGS, SCROLL_NONE, settings_return, page, 0, 0);
}

enum row_id { ROW_BRIGHT, ROW_AOD_STYLE, ROW_AOD_LEVEL, ROW_FACE, ROW_UNITS, ROW_TIMEFMT,
              ROW_ACCENT, ROW_MOTIF, ROW_SLEEP, ROW_HEIGHT, ROW_WEIGHT, ROW_HAND, ROW_BT,
              ROW_BATT, ROW_ABOUT, ROW_POWER, ROW_ERASE };

/* ---- "Erase data": the only on-watch way to delete stored health data -------
 *
 * Confirmed by a second tap on the same row rather than by a dedicated
 * confirmation screen. A 390 px round display has room for one clear question,
 * and the alternative costs a new SCR_SPL_* id, a draw function and a screen-table
 * entry for a control used approximately once in a device's life. The row arms
 * for ERASE_ARM_TICKS and disarms itself, so a stray tap while scrolling cannot
 * carry over.
 *
 * The erase itself is handed to hpi_sys_thread, NOT run here: it unlinks every
 * segment and record file on the external QSPI flash, which takes long enough to
 * stall the display thread and trip its task watchdog. The row polls for
 * completion and reports DONE / FAILED.
 *
 * The run state lives in the storage module, not here. This screen is created and
 * destroyed as the user navigates, and the erase outlives it -- keeping "is one
 * running?" in a screen-local atomic meant a teardown lost track of it and a
 * re-entry could submit a second one on top of the first. */
enum erase_ui { ERASE_IDLE = 0, ERASE_ARMED, ERASE_RUNNING, ERASE_DONE, ERASE_FAILED };

#define ERASE_TICK_MS    250
#define ERASE_ARM_TICKS  24   /* ~6 s to think again */
#define ERASE_HOLD_TICKS 12   /* ~3 s showing the outcome */

static enum erase_ui s_erase_ui;
static lv_obj_t     *s_erase_val;    /* value label of the erase row (NULL when torn down) */
static lv_timer_t   *s_erase_timer;
static int           s_erase_ticks;

static const char *const accent_name[4] = {"Blue", "Ice", "Mint", "Violet"};
static const char *const aod_names[HPI_AOD_COUNT] = {"Digital", "Analog", "Status", "Match"};

/* P1-2: sleep-timeout choices, in seconds. Cycled in place like the other
 * toggles rather than pushing a picker screen - the old
 * SCR_SPL_SLEEP_TIMEOUT_SELECT roller lived in the orphaned device-user-settings
 * menu, which P2 deleted. Must stay inside hpi_settings_validate()'s 10-120 s
 * range, or the store will heal the value out from under this list on next boot. */
static const uint8_t sleep_choice[] = {10, 15, 30, 60, 120};

/* set a row's value text + accent/muted color */
static void row_val(lv_obj_t *val, const char *text)
{
    lv_label_set_text(val, text);
    lv_obj_set_style_text_color(val, lv_color_hex(MOVE_MUTED), 0);
}

/* refresh a value label from live state */
static void row_refresh(lv_obj_t *val, enum row_id id)
{
    char b[16];
    switch (id) {
    case ROW_BRIGHT:
        snprintf(b, sizeof(b), "%d%%", hpi_disp_get_brightness());
        row_val(val, b);
        break;
    case ROW_AOD_STYLE: row_val(val, hpi_v2_aod_get() ? "On" : "Off"); break;
    case ROW_AOD_LEVEL: row_val(val, hpi_aod_brighter() ? "Low" : "Dim"); break;
    case ROW_FACE:   row_val(val, hpi_face_name(hpi_v2_face_get())); break;
    case ROW_UNITS:  row_val(val, hpi_user_settings_get_temp_unit() ? "\xC2\xB0" "F" : "\xC2\xB0" "C"); break;
    case ROW_TIMEFMT:row_val(val, hpi_user_settings_get_time_format() ? "12 h" : "24 h"); break;
    case ROW_ACCENT: row_val(val, accent_name[hpi_accent_get() & 3]); break;
    case ROW_MOTIF:  row_val(val, hpi_v2_motif_get() ? "On" : "Off"); break;
    case ROW_SLEEP:
        snprintf(b, sizeof(b), "%d s", hpi_user_settings_get_sleep_timeout());
        row_val(val, b);
        break;
    case ROW_HEIGHT: snprintf(b, sizeof(b), "%d cm", hpi_user_settings_get_height()); row_val(val, b); break;
    case ROW_WEIGHT: snprintf(b, sizeof(b), "%d kg", hpi_user_settings_get_weight()); row_val(val, b); break;
    case ROW_HAND:   row_val(val, hpi_user_settings_get_hand_worn() ? "Right" : "Left"); break;
    /* A4: live link state, not a toggle. An advertising on/off control is out of
     * scope on purpose — turning the radio off would strand the mobile app and,
     * with it, the only OTA path back. */
    case ROW_BT:     row_val(val, hpi_ble_is_connected() ? "Connected" : "Ready"); break;
    case ROW_BATT:   hpi_ui_bind_batt_pct(val); break;
    case ROW_ABOUT:  row_val(val, APP_VERSION_STRING); break;
    case ROW_ERASE:
        switch (s_erase_ui) {
        case ERASE_ARMED:   lv_label_set_text(val, "Confirm");   break;
        case ERASE_RUNNING: lv_label_set_text(val, "..."); break;
        case ERASE_DONE:    lv_label_set_text(val, "DONE");    break;
        case ERASE_FAILED:  lv_label_set_text(val, "FAILED");  break;
        default:            lv_label_set_text(val, "Erase");   break;
        }
        /* Red whenever it is armed or has failed — this is the one row on the
         * screen where a mis-tap costs the user data. */
        lv_obj_set_style_text_color(val, lv_color_hex(
            (s_erase_ui == ERASE_ARMED || s_erase_ui == ERASE_FAILED) ? MOVE_PINK : MOVE_MUTED), 0);
        break;
    default: break;
    }
}

/* Drives both the arm countdown and the completion poll. One timer, because the
 * two states are mutually exclusive and a second lv_timer would be one more thing
 * to cancel on screen teardown. */
static void erase_tick_cb(lv_timer_t *t)
{
    if (s_erase_val == NULL) {
        lv_timer_del(t);
        s_erase_timer = NULL;
        return;
    }

    switch (s_erase_ui) {
    case ERASE_ARMED:
        if (++s_erase_ticks >= ERASE_ARM_TICKS) {
            s_erase_ui = ERASE_IDLE;   /* disarm: the user moved on */
            break;
        }
        return;

    case ERASE_RUNNING: {
        int st = hpi_storage_erase_state();
        if (st == HPI_STORAGE_ERASE_PENDING || st == HPI_STORAGE_ERASE_RUNNING) {
            return;                    /* still queued or unlinking */
        }
        /* DONE, or already acked by the other consumer (a phone-issued ERASE).
         * Test for "not still working" rather than for DONE specifically: the
         * result outlives the ack, so either way it is readable here. */
        s_erase_ui = (hpi_storage_erase_result() == 0) ? ERASE_DONE : ERASE_FAILED;
        s_erase_ticks = 0;
        hpi_storage_erase_ack();
        row_refresh(s_erase_val, ROW_ERASE);
        return;
    }

    case ERASE_DONE:
    case ERASE_FAILED:
        if (++s_erase_ticks < ERASE_HOLD_TICKS) {
            return;
        }
        s_erase_ui = ERASE_IDLE;
        break;

    default:
        break;
    }

    row_refresh(s_erase_val, ROW_ERASE);
    lv_timer_del(t);
    s_erase_timer = NULL;
}

static void erase_row_clicked(lv_obj_t *val)
{
    switch (s_erase_ui) {
    case ERASE_IDLE:
        s_erase_ui = ERASE_ARMED;
        s_erase_ticks = 0;
        break;

    case ERASE_ARMED:
        /* Confirmed. Hand the work off and let the tick report the outcome. */
        s_erase_ui = ERASE_RUNNING;
        s_erase_ticks = 0;
        hpi_storage_erase_submit();
        break;

    default:
        return;   /* running or showing a result — ignore taps */
    }

    if (s_erase_timer == NULL) {
        s_erase_timer = lv_timer_create(erase_tick_cb, ERASE_TICK_MS, NULL);
    }
    row_refresh(val, ROW_ERASE);
}

static void row_click_cb(lv_event_t *e)
{
    lv_obj_t *val = lv_event_get_user_data(e);
    enum row_id id = (enum row_id)(intptr_t)lv_obj_get_user_data(lv_event_get_target(e));
    bool rebuild = false;

    switch (id) {
    case ROW_BRIGHT: open_settings(MOVE_SET_BRIGHTNESS); return;
    case ROW_AOD_STYLE: open_settings(MOVE_SET_AOD); return;
    case ROW_AOD_LEVEL: hpi_aod_set_brighter(!hpi_aod_brighter()); break;
    case ROW_FACE:   hpi_load_scr_spl(SCR_SPL_FACE_PICKER, SCROLL_NONE, SCR_SPL_SETTINGS, settings_return, 0, 0); return;
    case ROW_UNITS:  hpi_user_settings_set_temp_unit(hpi_user_settings_get_temp_unit() ? 0 : 1); rebuild = true; break;
    case ROW_TIMEFMT:hpi_user_settings_set_time_format(hpi_user_settings_get_time_format() ? 0 : 1); break;
    case ROW_ACCENT: hpi_accent_set((hpi_accent_get() + 1) & 3); rebuild = true; break;
    case ROW_MOTIF:  hpi_v2_motif_set(!hpi_v2_motif_get()); rebuild = true; break;
    case ROW_SLEEP: {
        /* advance to the next choice, wrapping; land on the first choice if the
         * stored value isn't one of ours (e.g. set over BLE) */
        uint8_t cur = hpi_user_settings_get_sleep_timeout();
        size_t i = 0;
        for (size_t n = 0; n < ARRAY_SIZE(sleep_choice); n++) {
            if (sleep_choice[n] == cur) { i = (n + 1) % ARRAY_SIZE(sleep_choice); break; }
        }
        hpi_user_settings_set_sleep_timeout(sleep_choice[i]);
        break;
    }
    case ROW_HAND:   hpi_user_settings_set_hand_worn(hpi_user_settings_get_hand_worn() ? 0 : 1); break;
    case ROW_HEIGHT: hpi_load_scr_spl(SCR_SPL_HEIGHT_SELECT, SCROLL_UP, SCR_SPL_SETTINGS, 0, 0, 0); return;
    case ROW_WEIGHT: hpi_load_scr_spl(SCR_SPL_WEIGHT_SELECT, SCROLL_UP, SCR_SPL_SETTINGS, 0, 0, 0); return;
    case ROW_POWER:  hpi_power_dialog_open(); return;
    case ROW_ERASE:  erase_row_clicked(val); return;
    default: return;   /* bt/about not clickable here */
    }
    row_refresh(val, id);
    if (rebuild) {
        hpi_carousel_rebuild();   /* new face/accent/units on next home show */
    }
}

/* Screen teardown: drop the erase timer and forget the label it writes to.
 *
 * A submitted erase is deliberately NOT cancelled — it is already deleting files
 * and stopping half-way would leave the store in a worse state than either
 * finishing or never starting. It runs to completion on the workqueue and logs
 * its own result; only the UI goes away. */
static void settings_deleted_cb(lv_event_t *e)
{
    ARG_UNUSED(e);
    if (s_erase_timer != NULL) {
        lv_timer_del(s_erase_timer);
        s_erase_timer = NULL;
    }
    s_erase_val = NULL;
    s_erase_ui = ERASE_IDLE;
}

void gesture_down_scr_settings(void)
{
    if (hpi_power_dialog_close()) {
        return;
    }
    switch (settings_page) {
    case MOVE_SET_ROOT:
        hpi_load_scr_spl(settings_return, SCROLL_NONE, 0, 0, 0, 0);
        break;
    case MOVE_SET_AOD:
    case MOVE_SET_BRIGHTNESS:
        open_settings(MOVE_SET_DISPLAY);
        break;
    default:
        open_settings(MOVE_SET_ROOT);
        break;
    }
}

static void back_clicked(lv_event_t *event)
{
    ARG_UNUSED(event);
    gesture_down_scr_settings();
}

static void category_clicked(lv_event_t *event)
{
    open_settings((enum move_settings_page)(intptr_t)lv_event_get_user_data(event));
}

static void category(lv_obj_t *screen, enum move_settings_page page,
                     const char *title, const char *icon, int y)
{
    lv_obj_t *entry = move_button(screen, NULL, NULL, 320, 62, 0, y,
                                 MOVE_BG, MOVE_TEXT, category_clicked, (void *)(intptr_t)page);
    lv_obj_set_style_radius(entry, 0, 0);
    move_label(entry, icon, &symbols_move_38, MOVE_TEXT, LV_ALIGN_LEFT_MID, 14, -1);
    move_label(entry, title, &inter_move_29, MOVE_TEXT, LV_ALIGN_LEFT_MID, 83, 0);
    move_label(entry, MOVE_ICON_CHEVRON_RIGHT, &symbols_move_38, MOVE_TEXT, LV_ALIGN_RIGHT_MID, -8, 0);
    move_rule(entry, 319, 0, 29);
}

static lv_obj_t *row(lv_obj_t *list, const char *label, enum row_id id, bool tappable)
{
    const int height = settings_page == MOVE_SET_PROFILE ? 52 : 62;
    lv_obj_t *entry = move_box(list, 319, height, 0, 0, 0, MOVE_BG);
    const char *icon = NULL;
    if (id == ROW_BT) icon = SYM_BLUETOOTH;
    if (id == ROW_ABOUT) icon = "\xEE\x8C\xA2";
    if (icon != NULL) {
        move_label(entry, icon, &symbols_move_38, MOVE_TEXT, LV_ALIGN_LEFT_MID, 9, 0);
    } else if (id == ROW_BATT) {
        move_battery(entry, -132, 0);
    }
    move_label(entry, label, &HPI_FONT_LABEL, id == ROW_ERASE ? MOVE_PINK : MOVE_TEXT,
               LV_ALIGN_LEFT_MID, icon == NULL && id != ROW_BATT ? 14 : 60, 0);
    lv_obj_t *value = move_label(entry, "", &HPI_FONT_LABEL, MOVE_MUTED, LV_ALIGN_RIGHT_MID, -13, 0);
    row_refresh(value, id);
    if (tappable) {
        lv_obj_add_flag(entry, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_bg_color(entry, lv_color_hex(MOVE_LINE), LV_STATE_PRESSED);
        lv_obj_set_user_data(entry, (void *)(intptr_t)id);
        lv_obj_add_event_cb(entry, row_click_cb, LV_EVENT_CLICKED, value);
    }
    move_rule(entry, 318, 0, height / 2 - 2);
    return value;
}

static void select_aod(lv_event_t *event)
{
    int layout = (int)(intptr_t)lv_event_get_user_data(event);
    hpi_aod_style_set(layout);
    open_settings(MOVE_SET_AOD);
}

static void toggle_aod(lv_event_t *event)
{
    ARG_UNUSED(event);
    hpi_v2_aod_set(!hpi_v2_aod_get());
    open_settings(MOVE_SET_AOD);
}

static void build_aod(lv_obj_t *page)
{
    const bool on = hpi_v2_aod_get();
    lv_obj_t *toggle = move_button(page, NULL, NULL, 189, 53, 0, -76,
                                  on ? MOVE_BLUE : MOVE_LINE, MOVE_TEXT, toggle_aod, NULL);
    move_label(toggle, on ? "On" : "Off", &inter_move_29, MOVE_TEXT, LV_ALIGN_CENTER,
               on ? -49 : 49, 0);
    move_box(toggle, 38, 38, on ? 66 : -66, 0, LV_RADIUS_CIRCLE, MOVE_TEXT);
    for (int style = 0; style < HPI_AOD_COUNT; style++) {
        bool selected = hpi_aod_style_get() == style;
        int x = style % 2 ? 82 : -82, y = -16 + (style / 2) * 45;
        const lv_font_t *font = style < 2 ? &inter_move_29 : &HPI_FONT_LABEL;
        move_button(page, aod_names[style], font, 142, 40,
                    x, y, MOVE_BG, selected ? MOVE_TEXT : MOVE_MUTED,
                    select_aod, (void *)(intptr_t)style);
        if (selected) {
            move_box(page, 124, 5, x, y + 21, 2, MOVE_BLUE);
        }
    }
    move_rule(page, 310, 0, 63);
    lv_obj_t *level = move_list(page, 325, 63, 260);
    row(level, "Sleep brightness", ROW_AOD_LEVEL, true);
}

static void build_brightness(lv_obj_t *page)
{
    lv_obj_t *value = move_label(page, "", &inter_move_112, MOVE_TEXT, LV_ALIGN_CENTER, 0, -12);
    move_brightness(page, 225, 17, 0, 57, value);
    move_label(page, "Dim", &HPI_FONT_LABEL, MOVE_MUTED, LV_ALIGN_CENTER, -103, 92);
    move_label(page, "Bright", &HPI_FONT_LABEL, MOVE_MUTED, LV_ALIGN_CENTER, 96, 92);
}

static void build_settings_list(lv_obj_t *page)
{
    lv_obj_t *list = move_list(page, 326, settings_page == MOVE_SET_PROFILE ? 209 : 186, 95);
    lv_obj_set_style_pad_row(list, 0, 0);
    if (settings_page == MOVE_SET_DISPLAY) {
        row(list, "Watch face", ROW_FACE, true);
        row(list, "Always-on", ROW_AOD_STYLE, true);
        row(list, "Sleep after", ROW_SLEEP, true);
        row(list, "Brightness", ROW_BRIGHT, true);
        row(list, "Clock format", ROW_TIMEFMT, true);
        row(list, "Accent", ROW_ACCENT, true);
        row(list, "Orbit rim", ROW_MOTIF, true);
    } else if (settings_page == MOVE_SET_PROFILE) {
        row(list, "Temperature", ROW_UNITS, true);
        row(list, "Wrist", ROW_HAND, true);
        row(list, "Height", ROW_HEIGHT, true);
        row(list, "Weight", ROW_WEIGHT, true);
    } else {
        row(list, "Bluetooth", ROW_BT, false);
        row(list, "Battery", ROW_BATT, false);
        row(list, "Firmware", ROW_ABOUT, false);
        row(list, "Power off", ROW_POWER, true);
        s_erase_ui = (hpi_storage_erase_state() == HPI_STORAGE_ERASE_IDLE) ? ERASE_IDLE : ERASE_RUNNING;
        s_erase_ticks = 0;
        s_erase_val = row(list, "Stored data", ROW_ERASE, true);
        if (s_erase_ui == ERASE_RUNNING) {
            s_erase_timer = lv_timer_create(erase_tick_cb, ERASE_TICK_MS, NULL);
        }
    }
}

void draw_scr_settings(enum scroll_dir dir, uint32_t arg1, uint32_t arg2, uint32_t arg3, uint32_t arg4)
{
    ARG_UNUSED(arg3);
    ARG_UNUSED(arg4);
    static const char *const headings[MOVE_SET_COUNT] = {
        "Settings", "Display", "Profile", "Device", "Always-on", "Brightness",
    };

    if (arg1 == SCR_HOME || arg1 == SCR_SPL_PULLDOWN) {
        settings_return = arg1;
    }
    settings_page = arg2 < MOVE_SET_COUNT ? arg2 : MOVE_SET_ROOT;
    lv_obj_t *page = move_page();
    lv_obj_add_event_cb(page, settings_deleted_cb, LV_EVENT_DELETE, NULL);
    move_screen_title(page, headings[settings_page]);
    if (settings_page == MOVE_SET_ROOT) {
        category(page, MOVE_SET_DISPLAY, "Display", SYM_BRIGHT_HI, -75);
        category(page, MOVE_SET_PROFILE, "Profile", MOVE_ICON_PERSON, -12);
        category(page, MOVE_SET_DEVICE, "Device", SYM_WATCH, 51);
    } else if (settings_page == MOVE_SET_AOD) {
        build_aod(page);
    } else if (settings_page == MOVE_SET_BRIGHTNESS) {
        build_brightness(page);
    } else {
        build_settings_list(page);
    }
    move_button(page, SYM_BACK, &symbols_move_38, 92, 46, 0, 137,
                MOVE_BG, MOVE_TEXT, back_clicked, NULL);
    hpi_disp_set_curr_screen(SCR_SPL_SETTINGS);
    hpi_show_screen(page, dir);
}
