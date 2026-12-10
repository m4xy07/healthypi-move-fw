/* SPDX-License-Identifier: MIT */
#include <lvgl.h>
#include <string.h>

#include "hpi_watch_faces.h"
#include "ui/move_ui.h"
#include "ui/hpi_r0_theme.h"
#include "ui/hpi_ui_subjects.h"

static lv_obj_t *label_at(lv_obj_t *parent, const lv_font_t *font, uint32_t color,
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

static void caption(lv_obj_t *parent, int x, int y, const char *text)
{
    label_at(parent, &HPI_FONT_LABEL, 0xB0BABF, x, y, text, NULL);
}

static void compact_clock(lv_obj_t *parent, int y)
{
    label_at(parent, &HPI_FONT_VALUE, V2_VALUE, 0, y, "--:--", &subj_time);
    label_at(parent, &HPI_FONT_LABEL, V2_LABEL, 90, y, "", &subj_ampm);
}

static void radial_line(lv_layer_t *layer, int x, int y, int angle,
                        int start, int end, int width, uint32_t color)
{
    int sin_angle = lv_trigo_sin(angle);
    int cos_angle = lv_trigo_sin(angle + 90);
    lv_draw_line_dsc_t line;
    lv_draw_line_dsc_init(&line);
    line.color = lv_color_hex(color);
    line.width = width;
    line.round_start = 1;
    line.round_end = 1;
    line.p1.x = x + start * sin_angle / 32767;
    line.p1.y = y - start * cos_angle / 32767;
    line.p2.x = x + end * sin_angle / 32767;
    line.p2.y = y - end * cos_angle / 32767;
    lv_draw_line(layer, &line);
}

static void orbit_draw(lv_event_t *event)
{
    lv_area_t area;
    lv_obj_get_coords(lv_event_get_target(event), &area);
    lv_layer_t *layer = lv_event_get_layer(event);
    const int x = (area.x1 + area.x2) / 2;
    const int y = (area.y1 + area.y2) / 2;
    const bool sleeping = lv_event_get_user_data(event) != NULL;
    const int radius = sleeping ? 119 : 155;
    for (int hour = 0; hour < 12; hour++) {
        const bool cardinal = hour % 3 == 0;
        if (!sleeping || cardinal) {
            radial_line(layer, x, y, hour * 30, radius - (cardinal ? 16 : 8), radius,
                        cardinal ? 4 : 2, sleeping ? 0x54606C :
                        cardinal ? 0xD3DCDF : 0x526169);
        }
    }

    int minute = lv_subject_get_int(&subj_watch_minute);
    if (minute >= 0) {
        radial_line(layer, x, y, minute % 720 / 2, -7, radius / 2,
                    sleeping ? 5 : 9, sleeping ? 0xA1ABB5 : V2_VALUE);
        radial_line(layer, x, y, minute % 60 * 6, -10, radius * 3 / 4,
                    sleeping ? 3 : 5, sleeping ? 0x839AB2 : hpi_accent_rgb());
    }
}

static void orbit_update(lv_observer_t *observer, lv_subject_t *subject)
{
    ARG_UNUSED(subject);
    lv_obj_invalidate(lv_observer_get_target_obj(observer));
}

void hpi_face_build_analog(lv_obj_t *parent, bool sleeping)
{
    lv_obj_t *dial = lv_obj_create(parent);
    lv_obj_remove_style_all(dial);
    lv_obj_remove_flag(dial, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(dial, sleeping ? 256 : 326, sleeping ? 256 : 326);
    lv_obj_align(dial, LV_ALIGN_CENTER, 0, sleeping ? 0 : -14);
    lv_obj_add_event_cb(dial, orbit_draw, LV_EVENT_DRAW_MAIN, sleeping ? dial : NULL);
    if (!sleeping) {
        label_at(dial, &HPI_FONT_LABEL, V2_LABEL, 0, 86, "", &subj_date);
    }
    lv_subject_add_observer_obj(&subj_watch_minute, orbit_update, dial, NULL);
}

static void split_update(lv_observer_t *observer, lv_subject_t *subject)
{
    lv_obj_t *label = lv_observer_get_target_obj(observer);
    const char *clock = lv_subject_get_string(subject);
    const char *colon = strchr(clock, ':');
    if (colon == NULL) {
        lv_label_set_text(label, "--");
    } else if (lv_observer_get_user_data(observer) != NULL) {
        lv_label_set_text(label, colon + 1);
    } else {
        char hour[3] = {clock[0], 0, 0};
        if (colon - clock == 2) {
            hour[1] = clock[1];
        }
        lv_label_set_text(label, hour);
    }
}

void hpi_face_build_split(lv_obj_t *parent, bool sleeping)
{
    const lv_font_t *font = sleeping ? &HPI_FONT_VALUE : &HPI_FONT_HERO;
    lv_obj_t *hour = label_at(parent, font, sleeping ? 0xAFB9C4 : V2_VALUE,
                             0, sleeping ? -22 : -63, "--", NULL);
    lv_obj_t *minute = label_at(parent, font, sleeping ? 0x839AB2 : hpi_accent_rgb(),
                               0, sleeping ? 16 : 19, "--", NULL);
    lv_subject_add_observer_obj(&subj_time, split_update, hour, NULL);
    lv_subject_add_observer_obj(&subj_time, split_update, minute, minute);
    label_at(parent, &HPI_FONT_LABEL, sleeping ? 0x7B8894 : V2_LABEL,
             sleeping ? 42 : 78, 40, "", &subj_ampm);
    if (!sleeping) {
        label_at(parent, &HPI_FONT_LABEL, V2_LABEL, 0, 96, "", &subj_date);
    }
}

static void build_feature(lv_obj_t *parent, bool steps)
{
    const uint32_t accent = steps ? 0x66DC9D : 0xFF8EAB;
    compact_clock(parent, -90);
    caption(parent, 0, -29, steps ? "STEPS TODAY" : "HEART RATE");
    /* Smaller digits let six-digit step totals fit the round display. */
    label_at(parent, steps ? &HPI_FONT_VALUE : &HPI_FONT_HERO, accent,
             0, 26, "--", steps ? &subj_steps : &subj_hr);
    label_at(parent, &HPI_FONT_LABEL, V2_LABEL, 0, 94,
             steps ? "" : "BPM", steps ? &subj_act : NULL);
}

static void vital(lv_obj_t *parent, int x, int y, const char *title,
                  lv_subject_t *value, uint32_t color)
{
    caption(parent, x, y - 20, title);
    label_at(parent, &HPI_FONT_VALUE, color, x, y + 10, "--", value);
}

static void build_vitals(lv_obj_t *parent)
{
    compact_clock(parent, -110);
    vital(parent, -72, -28, "BPM", &subj_hr, 0xFF8EAB);
    vital(parent, 72, -28, "SPO2 %", &subj_spo2, 0x8FD8F1);
    vital(parent, -72, 58, "HRV MS", &subj_hrv, 0xBFADFF);
    vital(parent, 72, 58, "STEPS", &subj_steps, 0x66DC9D);
}

static void battery_bar_update(lv_observer_t *observer, lv_subject_t *subject)
{
    lv_bar_set_value(lv_observer_get_target_obj(observer),
                     lv_subject_get_int(subject), LV_ANIM_OFF);
}

static void build_meridian(lv_obj_t *parent)
{
    label_at(parent, &HPI_FONT_LABEL, 0xA6CBFF, 0, -102, "", &subj_date);
    label_at(parent, &HPI_FONT_HERO, V2_VALUE, 0, -26, "--:--", &subj_time);
    label_at(parent, &HPI_FONT_LABEL, V2_LABEL, 0, 23, "", &subj_ampm);
    lv_obj_t *bar = lv_bar_create(parent);
    lv_obj_set_size(bar, 166, 7);
    lv_obj_align(bar, LV_ALIGN_CENTER, 0, 62);
    lv_obj_set_style_bg_color(bar, lv_color_hex(0x263446), LV_PART_MAIN);
    lv_obj_set_style_bg_color(bar, lv_color_hex(0xA6CBFF), LV_PART_INDICATOR);
    lv_subject_add_observer_obj(&subj_batt, battery_bar_update, bar, NULL);
    lv_obj_t *battery = label_at(parent, &HPI_FONT_LABEL, V2_LABEL, 0, 92, "", NULL);
    hpi_ui_bind_batt_pct(battery);
}

void hpi_face_build_layout(lv_obj_t *parent, int face)
{
    switch (face) {
    case HPI_FACE_ORBIT: hpi_face_build_analog(parent, false); break;
    case HPI_FACE_SPLIT: hpi_face_build_split(parent, false); break;
    case HPI_FACE_PULSE: build_feature(parent, false); break;
    case HPI_FACE_STRIDE: build_feature(parent, true); break;
    case HPI_FACE_VITALS: build_vitals(parent); break;
    case HPI_FACE_MERIDIAN: build_meridian(parent); break;
    }
}
