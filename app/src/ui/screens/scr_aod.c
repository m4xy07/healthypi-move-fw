/* SPDX-License-Identifier: MIT */
#include <zephyr/kernel.h>
#include <lvgl.h>

#include "hpi_sys.h"
#include "hpi_watch_faces.h"
#include "ui/hpi_r0_theme.h"
#include "ui/hpi_surface.h"
#include "ui/hpi_ui_subjects.h"
#include "ui/move_ui.h"

static lv_obj_t *scr_aod;
static lv_obj_t *content;
static lv_obj_t *time_hint;
static int last_minute;

static void aod_wake_cb(lv_event_t *event)
{
    ARG_UNUSED(event);
    hpi_display_signal_touch_wakeup();
}

static void aod_deleted_cb(lv_event_t *event)
{
    if (lv_event_get_target(event) == scr_aod) {
        scr_aod = NULL;
        content = NULL;
        time_hint = NULL;
    }
}

static lv_obj_t *aod_label(lv_obj_t *parent, const lv_font_t *font, uint32_t color,
                           int x, int y, const char *text, lv_subject_t *value)
{
    lv_obj_t *label = lv_label_create(parent);
    lv_label_set_text(label, text);
    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
    lv_obj_align(label, LV_ALIGN_CENTER, x, y);
    if (value != NULL) {
        hpi_ui_bind_label(label, value);
    }
    return label;
}

void hpi_v2_aod_update(struct tm time, int battery, bool charging)
{
    static const int offsets[][2] = {
        {0, 0}, {4, -5}, {-5, 2}, {3, 5}, {-2, -4}, {6, 2}, {-6, -2}, {0, 5},
    };
    if (content == NULL) {
        return;
    }
    const int minute = hpi_sys_is_time_valid() ? time.tm_hour * 60 + time.tm_min : -1;
    if (minute == last_minute) {
        return;
    }
    last_minute = minute;
    if (minute < 0) {
        lv_obj_add_flag(content, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(time_hint, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    lv_obj_clear_flag(content, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(time_hint, LV_OBJ_FLAG_HIDDEN);
    hpi_ui_subj_set_time(time);
    hpi_ui_subj_set_batt(battery, charging);

    const size_t position = (minute / 10) % ARRAY_SIZE(offsets);
    lv_obj_align(content, LV_ALIGN_CENTER, offsets[position][0], offsets[position][1]);
}

void hpi_v2_aod_enter(void)
{
    if (scr_aod != NULL) {
        return;
    }
    hpi_scr_release_current();
    scr_aod = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(scr_aod, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(scr_aod, LV_OPA_COVER, 0);
    lv_obj_clear_flag(scr_aod, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(scr_aod, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(scr_aod, aod_wake_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(scr_aod, aod_deleted_cb, LV_EVENT_DELETE, NULL);

    content = lv_obj_create(scr_aod);
    lv_obj_remove_style_all(content);
    lv_obj_set_size(content, 340, 270);
    lv_obj_center(content);
    lv_obj_clear_flag(content, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    time_hint = aod_label(scr_aod, &HPI_FONT_LABEL, 0x7B8894, 0, 0, "Set time in app", NULL);

    const int style = hpi_aod_style_get();
    const int face = hpi_v2_face_get();
    const bool match = style == HPI_AOD_MATCH;
    const bool analog = style == HPI_AOD_ANALOG || (match && face == HPI_FACE_ORBIT);
    const bool status = style == HPI_AOD_STATUS ||
                        (match && (face == HPI_FACE_DIGITAL || face == HPI_FACE_MERIDIAN));
    if (analog) {
        hpi_face_build_analog(content, true);
    } else if (match && face == HPI_FACE_SPLIT) {
        hpi_face_build_split(content, true);
    } else {
        uint32_t color = 0xAFB9C4;
        if (match && face == HPI_FACE_PULSE) {
            color = 0xBE8799;
        } else if (match && face == HPI_FACE_STRIDE) {
            color = 0x8CBAA4;
        } else if (match && (face == HPI_FACE_MERIDIAN || face == HPI_FACE_VITALS)) {
            color = 0x91ACC9;
        }
        const lv_font_t *clock_font = status ? &HPI_FONT_HERO : &inter_move_108;
        aod_label(content, clock_font, color, 0, status ? -37 : -17, "--:--", &subj_time);
        aod_label(content, &HPI_FONT_LABEL, 0x7B8894, 0, status ? 16 : 56, "", &subj_ampm);
        if (status) {
            move_box(content, 115, 2, 0, 43, 1, 0x39545C);
            aod_label(content, &HPI_FONT_LABEL, 0x7B8894, -40, 72, "", &subj_short_date);
            lv_obj_t *battery = aod_label(content, &HPI_FONT_LABEL, 0x91A9AF, 77, 72, "", NULL);
            hpi_ui_bind_batt_pct(battery);
        }
    }

    const bool valid = hpi_sys_is_time_valid();
    if (valid) {
        lv_obj_add_flag(time_hint, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(content, LV_OBJ_FLAG_HIDDEN);
    }
    last_minute = -2;
    lv_scr_load(scr_aod);
}

void hpi_v2_aod_exit(void)
{
    /* The display state machine has loaded the next screen before teardown. */
    if (scr_aod != NULL && lv_scr_act() != scr_aod) {
        lv_obj_del(scr_aod);
    }
}
