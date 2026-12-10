/* SPDX-License-Identifier: MIT */
#include <lvgl.h>
#include <string.h>

#include "health/hpi_health_store.h"
#include "hpi_watch_faces.h"
#include "ui/hpi_r0_theme.h"
#include "ui/hpi_reference_ui.h"
#include "ui/hpi_surface.h"
#include "ui/hpi_ui_subjects.h"
#include "ui/move_ui.h"

static lv_obj_t *value(lv_obj_t *face, lv_subject_t *subject, const lv_font_t *font,
                       uint32_t color, int x, int y)
{
    lv_obj_t *label = move_label(face, "--", font, color, LV_ALIGN_CENTER, x, y);
    hpi_ui_bind_label(label, subject);
    return label;
}

static void short_date(lv_obj_t *face, uint32_t ink, int y)
{
    value(face, &subj_short_date, &inter_move_29, ink, 0, y);
}

static void value_unit_changed(lv_observer_t *observer, lv_subject_t *subject)
{
    lv_obj_t *label = lv_observer_get_target_obj(observer);
    const char *raw = lv_subject_get_string(subject);
    if (strcmp(raw, "--") == 0) {
        lv_label_set_text(label, raw);
    } else {
        lv_label_set_text_fmt(label, "%s%s", raw, (const char *)lv_observer_get_user_data(observer));
    }
}

static void bind_unit(lv_obj_t *label, lv_subject_t *subject, const char *unit)
{
    lv_subject_add_observer_obj(subject, value_unit_changed, label, (void *)unit);
}

static void stat(lv_obj_t *face, const char *icon, int x, int y, uint32_t ink,
                 lv_subject_t *subject, const char *unit)
{
    lv_obj_t *group = move_box(face, 162, 32, x, y, 0, MOVE_BG);
    const lv_font_t *icon_font = subject == &subj_hrv ? &matsym_24 : &HPI_FONT_ICON_LG;
    move_label(group, icon, icon_font, ink, LV_ALIGN_LEFT_MID, 1, 0);
    lv_obj_t *reading = move_label(group, "--", &HPI_FONT_LABEL, MOVE_TEXT,
                                   LV_ALIGN_LEFT_MID, 32, 0);
    bind_unit(reading, subject, unit);
}

static void digital(lv_obj_t *face)
{
    short_date(face, MOVE_TEXT, -134);
    value(face, &subj_time, &inter_move_112, MOVE_TEXT, 0, -36);
    move_rule(face, 306, 0, 51);
    move_box(face, 2, 29, -9, 85, 1, MOVE_LINE);
    stat(face, SYM_HR, -80, 85, MOVE_PINK, &subj_hr, " bpm");
    stat(face, SYM_STEPS, 83, 85, MOVE_BLUE, &subj_steps, " steps");
    hpi_reference_dots(face, 0);
}

static void minimal(lv_obj_t *face)
{
    short_date(face, MOVE_TEXT, -110);
    value(face, &subj_time, &inter_move_108, MOVE_TEXT, 0, -14);
    value(face, &subj_ampm, &inter_move_29, MOVE_MUTED, 0, 86);
}

static void clock_part(lv_observer_t *obs, lv_subject_t *subject)
{
    lv_obj_t *label = lv_observer_get_target_obj(obs);
    const char *time = lv_subject_get_string(subject);
    const char *colon = strchr(time, ':');
    if (colon == NULL || colon == time || colon - time > 2) {
        lv_label_set_text(label, "--");
    } else if (lv_observer_get_user_data(obs) != NULL) {
        lv_label_set_text(label, colon + 1);
    } else {
        char hours[3] = {time[0], colon - time == 2 ? time[1] : '\0', '\0'};
        lv_label_set_text(label, hours);
    }
}

void hpi_face_build_split(lv_obj_t *face, bool sleeping)
{
    const lv_font_t *font = sleeping ? &HPI_FONT_HERO : &inter_move_112;
    lv_obj_t *hours = move_label(face, "--", font, sleeping ? 0xA2ACB6 : MOVE_TEXT,
                                 LV_ALIGN_CENTER, -80, -14);
    lv_obj_t *minutes = move_label(face, "--", font, sleeping ? 0x638696 : hpi_accent_rgb(),
                                   LV_ALIGN_CENTER, 80, -14);
    lv_subject_add_observer_obj(&subj_time, clock_part, hours, NULL);
    lv_subject_add_observer_obj(&subj_time, clock_part, minutes, minutes);
    move_box(face, 2, sleeping ? 91 : 131, 0, -11, 1, sleeping ? 0x334550 : MOVE_LINE);
    if (!sleeping) {
        short_date(face, MOVE_MUTED, 85);
    }
}

static void radial(lv_layer_t *layer, int x, int y, int angle, int from,
                    int to, int width, uint32_t color)
{
    int sin_angle = lv_trigo_sin(angle);
    int cos_angle = lv_trigo_sin(angle + 90);
    lv_draw_line_dsc_t stroke;
    lv_draw_line_dsc_init(&stroke);
    stroke.color = lv_color_hex(color);
    stroke.width = width;
    stroke.round_start = 1;
    stroke.round_end = 1;
    stroke.p1.x = x + from * sin_angle / 32767;
    stroke.p1.y = y - from * cos_angle / 32767;
    stroke.p2.x = x + to * sin_angle / 32767;
    stroke.p2.y = y - to * cos_angle / 32767;
    lv_draw_line(layer, &stroke);
}

static void orbit_draw(lv_event_t *event)
{
    int mode = (int)(intptr_t)lv_event_get_user_data(event);
    const bool sleeping = mode == 1;
    const bool small = mode == 2;
    lv_obj_t *dial = lv_event_get_target(event);
    lv_area_t bounds;
    lv_obj_get_coords(dial, &bounds);
    lv_layer_t *layer = lv_event_get_layer(event);
    int x = (bounds.x1 + bounds.x2) / 2, y = (bounds.y1 + bounds.y2) / 2;
    const int radius = (bounds.x2 - bounds.x1) / 2;
    for (int mark = 0; mark < 12; mark++) {
        if (mark % 3 != 0 || sleeping || small) {
            radial(layer, x, y, mark * 30, radius - 20, radius - 6,
                   small ? 4 : 3, sleeping ? 0x617586 : MOVE_TEXT);
        }
    }
    int minute = lv_subject_get_int(&subj_watch_minute);
    if (minute < 0) {
        return;
    }
    radial(layer, x, y, minute % 720 / 2, 1, radius * 50 / 100,
           small ? 8 : 11, sleeping ? 0x98A9B9 : MOVE_TEXT);
    radial(layer, x, y, (minute % 60) * 6, 1, radius * 80 / 100,
           small ? 7 : 9, sleeping ? 0x8799A6 : MOVE_TEXT);
    if (!sleeping) {
        uint32_t blue = small ? MOVE_PINK : hpi_accent_rgb();
        int second = lv_subject_get_int(&subj_sec);
        radial(layer, x, y, small ? 213 : second * 6, -13, radius * 88 / 100, 2, blue);
        radial(layer, x, y, 0, -1, 1, small ? 20 : 24, blue);
        radial(layer, x, y, 0, -1, 1, small ? 10 : 13, MOVE_BG);
    }
}

static void orbit_changed(lv_observer_t *observer, lv_subject_t *subject)
{
    LV_UNUSED(subject);
    lv_obj_invalidate(lv_observer_get_target_obj(observer));
}

static void build_analog(lv_obj_t *face, int mode)
{
    const bool sleeping = mode == 1;
    const bool compact = mode == 2;
    int size = compact ? 210 : (sleeping ? 252 : 325);
    lv_obj_t *dial = move_box(face, size, size, 0, compact ? -12 : -7, LV_RADIUS_CIRCLE, MOVE_BG);
    if (compact && hpi_v2_motif_get()) {
        move_outline(dial, 2, MOVE_LINE);
    }
    lv_obj_add_event_cb(dial, orbit_draw, LV_EVENT_DRAW_MAIN, (void *)(intptr_t)mode);
    lv_subject_add_observer_obj(&subj_watch_minute, orbit_changed, dial, NULL);
    if (!sleeping && !compact) {
        lv_subject_add_observer_obj(&subj_sec, orbit_changed, dial, NULL);
        move_label(face, "12", &HPI_FONT_VALUE, MOVE_TEXT, LV_ALIGN_CENTER, 0, -146);
        move_label(face, "3", &HPI_FONT_VALUE, MOVE_TEXT, LV_ALIGN_CENTER, 148, -7);
        move_label(face, "6", &HPI_FONT_VALUE, MOVE_TEXT, LV_ALIGN_CENTER, 0, 146);
        move_label(face, "9", &HPI_FONT_VALUE, MOVE_TEXT, LV_ALIGN_CENTER, -148, -7);
        value(dial, &subj_short_date, &HPI_FONT_LABEL, MOVE_MUTED, 0, 86);
    }
}

void hpi_face_build_analog(lv_obj_t *face, bool sleeping)
{
    build_analog(face, sleeping ? 1 : 0);
}

void hpi_face_build_analog_preview(lv_obj_t *face)
{
    build_analog(face, 2);
}

static void pulse(lv_obj_t *face)
{
    move_screen_title(face, "Heart rate");
    lv_obj_t *hero = move_box(face, LV_SIZE_CONTENT, LV_SIZE_CONTENT, 0, -59, 0, MOVE_BG);
    lv_obj_set_flex_flow(hero, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(hero, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(hero, 9, 0);
    value(hero, &subj_hr, &inter_move_112, MOVE_TEXT, 0, 0);
    move_label(hero, "bpm", &inter_move_29, MOVE_MUTED, LV_ALIGN_CENTER, 0, 0);
    hpi_reference_history(face, HPI_HS_T_HR, 0, 48);
    value(face, &subj_hr_resting, &HPI_FONT_LABEL, MOVE_MUTED, 0, 113);
    hpi_reference_dots(face, 1);
}

static void vitals(lv_obj_t *face)
{
    move_screen_title(face, "Blood oxygen");
    lv_obj_t *blood_oxygen = move_label(face, "--", &inter_move_112, MOVE_TEXT,
                                        LV_ALIGN_CENTER, 0, -62);
    bind_unit(blood_oxygen, &subj_spo2, "%");
    hpi_reference_history(face, HPI_HS_T_SPO2, 0, 16);
    move_rule(face, 307, 0, 59);
    move_box(face, 2, 28, -4, 88, 1, MOVE_LINE);
    stat(face, SYM_HR, -73, 89, MOVE_PINK, &subj_hr, " bpm");
    stat(face, SYM_TREND, 84, 89, MOVE_MUTED, &subj_hrv, " ms HRV");
    hpi_reference_dots(face, 1);
}

static void charge_level(lv_observer_t *observer, lv_subject_t *subject)
{
    lv_bar_set_value(lv_observer_get_target_obj(observer), lv_subject_get_int(subject), LV_ANIM_OFF);
}

static void meridian(lv_obj_t *face)
{
    short_date(face, MOVE_TEXT, -125);
    value(face, &subj_time, &inter_move_112, MOVE_TEXT, 0, -33);
    lv_obj_t *bar = lv_bar_create(face);
    lv_obj_set_size(bar, 285, 15);
    lv_obj_align(bar, LV_ALIGN_CENTER, 0, 55);
    lv_obj_set_style_bg_color(bar, lv_color_hex(MOVE_LINE), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_bg_color(bar, lv_color_hex(MOVE_BLUE), LV_PART_INDICATOR);
    lv_obj_set_style_radius(bar, LV_RADIUS_CIRCLE, LV_PART_MAIN);
    lv_obj_set_style_radius(bar, LV_RADIUS_CIRCLE, LV_PART_INDICATOR);
    lv_subject_add_observer_obj(&subj_batt, charge_level, bar, NULL);
    move_battery(face, -36, 109);
    lv_obj_t *battery = move_label(face, "--%", &inter_move_29, MOVE_TEXT,
                                   LV_ALIGN_CENTER, 23, 109);
    hpi_ui_bind_batt_pct(battery);
}

void hpi_face_build_layout(lv_obj_t *face, int id)
{
    lv_obj_set_style_bg_color(face, lv_color_hex(MOVE_BG), 0);
    lv_obj_set_style_bg_opa(face, LV_OPA_COVER, 0);
    switch (id) {
    case HPI_FACE_MINIMAL: minimal(face); break;
    case HPI_FACE_ORBIT: hpi_face_build_analog(face, false); break;
    case HPI_FACE_SPLIT: hpi_face_build_split(face, false); break;
    case HPI_FACE_PULSE: pulse(face); break;
    case HPI_FACE_STRIDE: hpi_reference_steps(face); break;
    case HPI_FACE_VITALS: vitals(face); break;
    case HPI_FACE_MERIDIAN: meridian(face); break;
    default: digital(face); break;
    }
}
