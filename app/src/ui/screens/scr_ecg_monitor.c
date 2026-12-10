/* SPDX-License-Identifier: MIT */
#include <zephyr/kernel.h>
#include <lvgl.h>

#include "health/hpi_health_store.h"
#include "hpi_common_types.h"
#include "hpi_evt.h"
#include "hpi_sys.h"
#include "ui/hpi_r0_theme.h"
#include "ui/hpi_surface.h"
#include "ui/hpi_ui_subjects.h"
#include "ui/move_ui.h"

#define ECG_REC_SECS 30

lv_obj_t *g_ecg_wave;
bool g_ecg_active;

static lv_obj_t *s_idle;
static lv_obj_t *s_last_meta;
static lv_obj_t *s_coaching;
static lv_obj_t *s_settle;
static lv_obj_t *s_count;
static lv_obj_t *s_count_unit;
static lv_obj_t *s_remaining;
static lv_obj_t *s_progress;
static lv_obj_t *s_cancel;
static lv_obj_t *s_finish_badge;
static lv_obj_t *s_finish_line;
static lv_obj_t *s_done;
static bool s_completed;

enum ecg_view { ECG_IDLE, ECG_WAIT, ECG_SETTLE, ECG_RECORD, ECG_DONE };

static void shown(lv_obj_t *object, bool visible)
{
    if (visible) {
        lv_obj_remove_flag(object, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(object, LV_OBJ_FLAG_HIDDEN);
    }
}

static void apply_view(enum ecg_view view)
{
    if (s_idle == NULL) return;
    shown(s_idle, view == ECG_IDLE);
    shown(s_coaching, view == ECG_WAIT || view == ECG_SETTLE);
    shown(s_settle, view == ECG_SETTLE);
    shown(s_count, view == ECG_RECORD);
    shown(s_count_unit, view == ECG_RECORD);
    shown(s_remaining, view == ECG_RECORD);
    shown(g_ecg_wave, view == ECG_RECORD);
    shown(s_progress, view == ECG_RECORD);
    shown(s_cancel, view != ECG_IDLE && view != ECG_DONE);
    shown(s_finish_badge, view == ECG_DONE);
    shown(s_finish_line, view == ECG_DONE);
    shown(s_done, view == ECG_DONE);
}

void hpi_ecg_monitor_start(void)
{
    if (s_idle == NULL) return;
    s_completed = false;
    hpi_wave_monitor_reset(g_ecg_wave);
    lv_label_set_text(s_coaching, "Place fingers");
    g_ecg_active = true;
    k_event_post(&ecg_evt, EVT_ECG_START);
    apply_view(ECG_WAIT);
}

static void start_clicked(lv_event_t *event)
{
    ARG_UNUSED(event);
    hpi_ecg_monitor_start();
}

void hpi_ecg_monitor_leave(void)
{
    if (g_ecg_active) {
        g_ecg_active = false;
        k_event_post(&ecg_evt, EVT_ECG_CANCEL);
    }
    s_completed = false;
    apply_view(ECG_IDLE);
}

static void cancel_clicked(lv_event_t *event)
{
    ARG_UNUSED(event);
    hpi_ecg_monitor_leave();
}

static void done_clicked(lv_event_t *event)
{
    ARG_UNUSED(event);
    hpi_ecg_monitor_leave();
    hpi_load_scr_spl(SCR_SPL_METRICS, SCROLL_NONE, 1, 0, 0, 0);
}

static void screen_deleted(lv_event_t *event)
{
    ARG_UNUSED(event);
    s_idle = NULL;
    s_last_meta = NULL;
    g_ecg_wave = NULL;
    g_ecg_active = false;
    s_completed = false;
}

static void ecg_update_last_meta(void)
{
    if (s_last_meta == NULL) {
        return;
    }

    int32_t value = 0;
    int64_t ts_utc = 0;
    uint32_t uptime_ms = 0;

    struct hpi_hs_sample sm;
    if (hpi_hs_get_latest(HPI_HS_T_ECG_HR, &sm) && sm.value > 0) {
        value = sm.value;
        ts_utc = sm.ts_utc;
    } else {
        uint16_t d_hr = 0;
        if (hpi_disp_get_last_ecg_hr(&d_hr, &ts_utc, &uptime_ms) && d_hr > 0) {
            value = d_hr;
        }
    }

    if (value <= 0) {
        lv_label_set_text(s_last_meta, "-");
        return;
    }

    char ago[16];
    if (hpi_sys_is_time_valid() && ts_utc > 0) {
        hpi_ui_format_ago(ts_utc, ago, sizeof(ago));
        if (ago[0] != '-' || ago[1] != '-') {
            lv_label_set_text_fmt(s_last_meta, "BPM \xC2\xB7 %s", ago);
            return;
        }
    }

    if (uptime_ms != 0) {
        uint32_t d = (k_uptime_get_32() - uptime_ms) / 1000U;
        if (d < 60U) {
            lv_label_set_text(s_last_meta, "BPM \xC2\xB7 JUST NOW");
        } else if (d < 3600U) {
            lv_label_set_text_fmt(s_last_meta, "BPM \xC2\xB7 %uM AGO", d / 60U);
        } else if (d < 86400U) {
            lv_label_set_text_fmt(s_last_meta, "BPM \xC2\xB7 %uH AGO", d / 3600U);
        } else {
            lv_label_set_text_fmt(s_last_meta, "BPM \xC2\xB7 %uD AGO", d / 86400U);
        }
        return;
    }

    /* Value known but no usable age signal — still show the unit. */
    lv_label_set_text(s_last_meta, "BPM");
}

void hpi_ecg_trend_refresh(void)
{
    ecg_update_last_meta();
}


void hpi_ecg_monitor_update(int status, int progress_timer, bool recording_saved)
{
    if (s_idle == NULL) return;

    if (status == HPI_ECG_STATUS_COMPLETE) {
        s_completed = true;
        g_ecg_active = false;
        ecg_update_last_meta();
        lv_label_set_text(s_finish_line, recording_saved ? "Recording saved" : "Recording not saved");
        lv_obj_t *icon = lv_obj_get_child(s_finish_badge, 0);
        lv_label_set_text(icon, recording_saved ? MOVE_ICON_CHECK : "!");
        lv_obj_set_style_text_font(icon, recording_saved ? &symbols_move_104 : &inter_move_29, 0);
        lv_obj_set_style_text_color(icon, lv_color_hex(recording_saved ? MOVE_BLUE : MOVE_PINK), 0);
        move_outline(s_finish_badge, 5, recording_saved ? MOVE_BLUE : MOVE_PINK);
        apply_view(ECG_DONE);
        return;
    }
    if (status != HPI_ECG_STATUS_STREAMING) {
        g_ecg_active = false;
        if (!s_completed) {
            ecg_update_last_meta();
            apply_view(ECG_IDLE);
        }
        return;
    }

    if (!g_ecg_active) {
        hpi_wave_monitor_reset(g_ecg_wave);
        g_ecg_active = true;
    }
    if (progress_timer == (int)HPI_ECG_UI_WAIT_LEADS ||
        progress_timer == (int)HPI_ECG_UI_LEADS_OFF) {
        lv_label_set_text(s_coaching, progress_timer == (int)HPI_ECG_UI_LEADS_OFF ?
                                      "Fingers lifted" : "Place fingers");
        apply_view(ECG_WAIT);
    } else if (progress_timer > ECG_REC_SECS) {
        lv_label_set_text_fmt(s_settle, "%d", progress_timer - ECG_REC_SECS);
        lv_label_set_text(s_coaching, "Hold still");
        apply_view(ECG_SETTLE);
    } else {
        int seconds = CLAMP(progress_timer, 0, ECG_REC_SECS);
        lv_label_set_text_fmt(s_count, "%d", seconds);
        lv_bar_set_value(s_progress, (ECG_REC_SECS - seconds) * 100 / ECG_REC_SECS, LV_ANIM_OFF);
        apply_view(ECG_RECORD);
    }
}

void hpi_ecg_monitor_into(lv_obj_t *parent)
{
    lv_obj_add_event_cb(parent, screen_deleted, LV_EVENT_DELETE, NULL);
    move_screen_title(parent, "ECG");
    s_idle = move_box(parent, 390, 312, 0, 41, 0, MOVE_BG);
    lv_obj_t *reading = move_label(s_idle, "--", &inter_move_112, MOVE_TEXT, LV_ALIGN_CENTER, 0, -91);
    hpi_ui_bind_label(reading, &subj_ecg);
    s_last_meta = move_label(s_idle, "", &HPI_FONT_LABEL, MOVE_MUTED, LV_ALIGN_CENTER, 0, -15);
    move_button(s_idle, "Start", &inter_move_29, 204, 55, 0, 85, MOVE_BLUE, MOVE_TEXT, start_clicked, NULL);

    s_coaching = move_label(parent, "", &inter_move_29, MOVE_MUTED, LV_ALIGN_CENTER, 0, 18);
    s_settle = move_label(parent, "", &inter_move_112, MOVE_TEXT, LV_ALIGN_CENTER, 0, -61);
    s_count = move_label(parent, "30", &inter_move_112, MOVE_TEXT, LV_ALIGN_CENTER, -18, -62);
    s_count_unit = move_label(parent, "s", &inter_move_29, MOVE_TEXT, LV_ALIGN_CENTER, 60, -37);
    s_remaining = move_label(parent, "remaining", &inter_move_29, MOVE_MUTED, LV_ALIGN_CENTER, 0, -5);

    g_ecg_wave = hpi_wave_monitor_create(parent, 342, 86, lv_color_hex(MOVE_TEXT));
    lv_obj_align(g_ecg_wave, LV_ALIGN_CENTER, 0, 50);
    hpi_wave_monitor_set_window(g_ecg_wave, 640);

    s_progress = lv_bar_create(parent);
    lv_obj_set_size(s_progress, 286, 7);
    lv_obj_align(s_progress, LV_ALIGN_CENTER, 0, 98);
    lv_obj_set_style_bg_color(s_progress, lv_color_hex(MOVE_LINE), LV_PART_MAIN);
    lv_obj_set_style_bg_color(s_progress, lv_color_hex(MOVE_BLUE), LV_PART_INDICATOR);
    s_cancel = move_button(parent, "Cancel", &inter_move_29, 162, 46, 0, 139,
                           MOVE_BG, MOVE_TEXT, cancel_clicked, NULL);
    move_outline(s_cancel, 2, MOVE_TEXT);

    s_finish_badge = move_box(parent, 113, 113, 0, -33, LV_RADIUS_CIRCLE, MOVE_BG);
    move_outline(s_finish_badge, 5, MOVE_BLUE);
    move_label(s_finish_badge, MOVE_ICON_CHECK, &symbols_move_104, MOVE_BLUE, LV_ALIGN_CENTER, 0, 0);
    s_finish_line = move_label(parent, "", &inter_move_29, MOVE_TEXT, LV_ALIGN_CENTER, 0, 62);
    s_done = move_button(parent, "Done", &inter_move_29, 204, 56, 0, 124,
                          MOVE_BLUE, MOVE_TEXT, done_clicked, NULL);

    s_completed = false;
    g_ecg_active = false;
    ecg_update_last_meta();
    apply_view(ECG_IDLE);
}
