/* SPDX-License-Identifier: MIT */
#include <lvgl.h>
#include <string.h>

#include "hpi_watch_faces.h"
#include "ui/hpi_r0_theme.h"
#include "ui/hpi_surface.h"
#include "ui/hpi_ui_subjects.h"
#include "ui/move_ui.h"

static void base(lv_obj_t *face, uint32_t background)
{
    lv_obj_set_style_bg_color(face, lv_color_hex(background), 0);
    lv_obj_set_style_bg_opa(face, LV_OPA_COVER, 0);
}

static lv_obj_t *value(lv_obj_t *parent, lv_subject_t *subject, const lv_font_t *font,
                       uint32_t ink, int x, int y)
{
    lv_obj_t *label = move_label(parent, "--", font, ink, LV_ALIGN_CENTER, x, y);
    hpi_ui_bind_label(label, subject);
    return label;
}

static void caption(lv_obj_t *parent, const char *text, uint32_t ink, int x, int y)
{
    move_label(parent, text, &HPI_FONT_LABEL, ink, LV_ALIGN_CENTER, x, y);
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

static void separate_clock(lv_obj_t *face, int x1, int y1, int x2, int y2, uint32_t minute_ink)
{
    lv_obj_t *hours = move_label(face, "--", &saira_move_122, MOVE_TEXT,
                                 LV_ALIGN_CENTER, x1, y1);
    lv_obj_t *minutes = move_label(face, "--", &saira_move_122, minute_ink,
                                   LV_ALIGN_CENTER, x2, y2);
    lv_subject_add_observer_obj(&subj_time, clock_part, hours, NULL);
    lv_subject_add_observer_obj(&subj_time, clock_part, minutes, minutes);
}

static void date_line(lv_obj_t *face, uint32_t ink, int y)
{
    value(face, &subj_date, &HPI_FONT_LABEL, ink, 0, y);
}

static void digital(lv_obj_t *face)
{
    base(face, MOVE_BG);
    move_box(face, 145, 228, -65, -1, 41, 0x142C54);
    separate_clock(face, -65, -53, -65, 49, hpi_accent_rgb());
    date_line(face, MOVE_MUTED, -132);
    value(face, &subj_ampm, &HPI_FONT_LABEL, MOVE_ICE, 79, -99);
    value(face, &subj_hr, &HPI_FONT_VALUE, MOVE_PINK, 79, -48);
    caption(face, "BPM", MOVE_MUTED, 79, -20);
    move_box(face, 83, 2, 79, 5, 1, MOVE_LINE);
    value(face, &subj_steps, &HPI_FONT_VALUE, MOVE_GREEN, 79, 38);
    caption(face, "STEPS", MOVE_MUTED, 79, 67);
    lv_obj_t *battery = move_label(face, "", &HPI_FONT_LABEL, MOVE_MUTED,
                                  LV_ALIGN_CENTER, 79, 106);
    hpi_ui_bind_batt_pct(battery);
}

static void minimal(lv_obj_t *face)
{
    base(face, 0x010302);
    separate_clock(face, -81, -1, 81, -1, 0x9AA8A4);
    move_box(face, 4, 86, 0, 0, 2, 0x3C554C);
    move_box(face, 12, 4, 0, -115, 2, MOVE_ICE);
    value(face, &subj_ampm, &HPI_FONT_LABEL, MOVE_MUTED, 0, -84);
    date_line(face, 0xBCC8C1, 96);
}

static void redrawn(lv_observer_t *observer, lv_subject_t *subject)
{
    LV_UNUSED(subject);
    lv_obj_invalidate(lv_observer_get_target_obj(observer));
}

static void radial(lv_layer_t *layer, int x, int y, int angle, int from,
                    int to, int width, uint32_t color)
{
    int sin_angle = lv_trigo_sin(angle);
    int cos_angle = lv_trigo_sin(angle + 90);
    lv_draw_line_dsc_t line;
    lv_draw_line_dsc_init(&line);
    line.color = lv_color_hex(color);
    line.width = width;
    line.round_start = 1;
    line.round_end = 1;
    line.p1.x = x + from * sin_angle / 32767;
    line.p1.y = y - from * cos_angle / 32767;
    line.p2.x = x + to * sin_angle / 32767;
    line.p2.y = y - to * cos_angle / 32767;
    lv_draw_line(layer, &line);
}

static void arc(lv_layer_t *layer, int x, int y, int radius, int start,
                int end, int width, uint32_t ink)
{
    if (end <= start) {
        return;
    }
    lv_draw_arc_dsc_t arc;
    lv_draw_arc_dsc_init(&arc);
    arc.center.x = x;
    arc.center.y = y;
    arc.radius = radius;
    arc.start_angle = start;
    arc.end_angle = end;
    arc.width = width;
    arc.rounded = 1;
    arc.color = lv_color_hex(ink);
    lv_draw_arc(layer, &arc);
}

static void center_of(lv_obj_t *object, int *x, int *y)
{
    lv_area_t bounds;
    lv_obj_get_coords(object, &bounds);
    *x = (bounds.x1 + bounds.x2) / 2;
    *y = (bounds.y1 + bounds.y2) / 2;
}

static void orbit_draw(lv_event_t *event)
{
    lv_layer_t *layer = lv_event_get_layer(event);
    bool dim = lv_event_get_user_data(event) != NULL;
    int x, y;
    center_of(lv_event_get_target(event), &x, &y);
    int radius = dim ? 115 : 152;
    if (!dim && hpi_v2_motif_get()) {
        arc(layer, x, y, radius + 4, 10, 167, 3, 0x4D4238);
        arc(layer, x, y, radius + 4, 190, 347, 3, 0x4D4238);
    }
    for (int mark = 0; mark < 12; ++mark) {
        bool cardinal = mark % 3 == 0;
        if (!dim || cardinal) {
            radial(layer, x, y, mark * 30, radius - 15, radius - 5,
                   cardinal ? 4 : 2, dim ? 0x627788 : 0xE3BD83);
        }
    }
    int minute = lv_subject_get_int(&subj_watch_minute);
    if (minute >= 0) {
        radial(layer, x, y, minute % 720 / 2, -8, radius * 48 / 100, 10,
               dim ? 0x9AACBA : 0xFFF2D8);
        radial(layer, x, y, minute % 60 * 6, -15, radius * 72 / 100, 5,
               dim ? 0x769998 : MOVE_ORANGE);
    }
}

void hpi_face_build_analog(lv_obj_t *parent, bool sleeping)
{
    lv_obj_t *dial = move_box(parent, sleeping ? 246 : 326, sleeping ? 246 : 326,
                             0, sleeping ? 0 : -10, LV_RADIUS_CIRCLE,
                             sleeping ? 0x000000 : 0x17120F);
    lv_obj_add_event_cb(dial, orbit_draw, LV_EVENT_DRAW_MAIN, sleeping ? dial : NULL);
    if (!sleeping) {
        move_label(dial, "12", &HPI_FONT_VALUE, 0xECD4A9, LV_ALIGN_CENTER, 0, -112);
        move_label(dial, "9", &HPI_FONT_VALUE, 0xECD4A9, LV_ALIGN_CENTER, -112, 0);
        move_label(dial, "3", &HPI_FONT_VALUE, 0xECD4A9, LV_ALIGN_CENTER, 112, 0);
        lv_obj_t *plate = move_box(dial, 142, 35, 0, 81, 8, 0x2E231C);
        date_line(plate, 0xECD4A9, 0);
    }
    lv_subject_add_observer_obj(&subj_watch_minute, redrawn, dial, NULL);
}

static void segment(lv_layer_t *layer, int x, int y, int w, int h, uint32_t ink)
{
    lv_area_t a = {x, y, x + w - 1, y + h - 1};
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_opa = LV_OPA_COVER;
    d.bg_color = lv_color_hex(ink);
    d.radius = 3;
    lv_draw_rect(layer, &d, &a);
}

static void segment_digit(lv_layer_t *layer, int x, int y, char digit, uint32_t on, bool dim)
{
    static const uint8_t patterns[] = {63, 6, 91, 79, 102, 109, 125, 7, 127, 111};
    static const uint8_t geometry[][4] = {
        {8, 0, 24, 6}, {33, 7, 6, 24}, {33, 35, 6, 24}, {8, 60, 24, 6},
        {1, 35, 6, 24}, {1, 7, 6, 24}, {8, 30, 24, 6},
    };
    uint8_t pattern = (digit >= '0' && digit <= '9') ? patterns[digit - '0'] : 0;
    for (int i = 0; i < 7; ++i) {
        bool lit = (pattern & (1u << i)) != 0;
        if (lit || !dim) {
            segment(layer, x + geometry[i][0], y + geometry[i][1], geometry[i][2],
                    geometry[i][3], lit ? on : 0x29412D);
        }
    }
}

static void split_draw(lv_event_t *event)
{
    lv_layer_t *layer = lv_event_get_layer(event);
    const char *time = lv_subject_get_string(&subj_time);
    const char *colon = strchr(time, ':');
    if (colon == NULL || colon == time || colon - time > 2) {
        return;
    }
    int x, y;
    center_of(lv_event_get_target(event), &x, &y);
    bool dim = lv_event_get_user_data(event) != NULL;
    const uint32_t ink = dim ? 0x6D886E : 0xCDEAA3;
    segment_digit(layer, x - 112, y - 33, colon - time == 2 ? time[0] : ' ', ink, dim);
    segment_digit(layer, x - 62, y - 33, colon[-1], ink, dim);
    segment_digit(layer, x + 21, y - 33, colon[1], ink, dim);
    segment_digit(layer, x + 71, y - 33, colon[2], ink, dim);
    segment(layer, x - 3, y - 16, 6, 6, ink);
    segment(layer, x - 3, y + 10, 6, 6, ink);
}

void hpi_face_build_split(lv_obj_t *face, bool sleeping)
{
    lv_obj_t *module = move_box(face, 282, 124, 0, sleeping ? 0 : -5, 15,
                               sleeping ? 0x000000 : 0x17261A);
    if (!sleeping) {
        lv_obj_set_style_border_width(module, 2, 0);
        lv_obj_set_style_border_color(module, lv_color_hex(0x394D36), 0);
        date_line(face, 0xB5BFA8, -108);
        value(face, &subj_ampm, &HPI_FONT_LABEL, 0xB5BFA8, 0, 84);
    }
    lv_obj_add_event_cb(module, split_draw, LV_EVENT_DRAW_MAIN, sleeping ? module : NULL);
    lv_subject_add_observer_obj(&subj_time, redrawn, module, NULL);
}

static void pulse(lv_obj_t *face)
{
    base(face, 0x15090F);
    value(face, &subj_time, &HPI_FONT_VALUE, MOVE_TEXT, 0, -115);
    lv_obj_t *panel = move_box(face, 239, 167, 0, -4, 34, 0x442134);
    caption(panel, "HEART RATE", 0xFFBEC8, 0, -51);
    value(panel, &subj_hr, &HPI_FONT_HERO, 0xFFF0EF, 0, 1);
    caption(panel, "BPM", MOVE_PINK, 0, 55);
    date_line(face, 0xCCADB9, 101);
}

static unsigned long steps_today(void)
{
    unsigned long result = 0;
    for (const char *p = lv_subject_get_string(&subj_steps); *p != '\0'; ++p) {
        if (*p >= '0' && *p <= '9') {
            result = result * 10 + (*p - '0');
        }
    }
    return result;
}

static void stride_draw(lv_event_t *event)
{
    lv_layer_t *layer = lv_event_get_layer(event);
    int x, y;
    center_of(lv_event_get_target(event), &x, &y);
    unsigned long steps = steps_today();
    int progress = steps >= 10000 ? 260 : (int)(steps * 260 / 10000);
    arc(layer, x, y, 159, 140, 400, 9, 0x32412A);
    arc(layer, x, y, 159, 140, 140 + progress, 9, MOVE_GREEN);
}

static void stride(lv_obj_t *face)
{
    base(face, 0x070D06);
    lv_obj_add_event_cb(face, stride_draw, LV_EVENT_DRAW_MAIN, NULL);
    lv_subject_add_observer_obj(&subj_steps, redrawn, face, NULL);
    value(face, &subj_time, &HPI_FONT_VALUE, MOVE_TEXT, 0, -99);
    value(face, &subj_ampm, &HPI_FONT_LABEL, MOVE_MUTED, 80, -99);
    value(face, &subj_steps, &inter_move_29, MOVE_GREEN, 0, -7);
    caption(face, "STEPS / 10K", 0xD1DFBF, 0, 37);
    value(face, &subj_act, &HPI_FONT_LABEL, 0x9BAF92, 0, 91);
}

static void vital(lv_obj_t *face, lv_subject_t *subject, const char *unit, int x, int y,
                  uint32_t fill, uint32_t ink)
{
    lv_obj_t *card = move_box(face, 133, 70, x, y, 14, fill);
    value(card, subject, &HPI_FONT_VALUE, ink, 0, -11);
    caption(card, unit, MOVE_MUTED, 0, 19);
}

static void vitals(lv_obj_t *face)
{
    base(face, 0x0B1021);
    value(face, &subj_time, &HPI_FONT_VALUE, MOVE_TEXT, 0, -121);
    value(face, &subj_ampm, &HPI_FONT_LABEL, MOVE_MUTED, 84, -121);
    vital(face, &subj_hr, "BPM", -71, -43, 0x35233F, MOVE_PINK);
    vital(face, &subj_spo2, "SPO2 %", 71, -43, 0x152A45, 0xA1D9FF);
    vital(face, &subj_hrv, "HRV MS", -71, 43, 0x25274B, 0xC9BBFF);
    vital(face, &subj_steps, "STEPS", 71, 43, 0x1C352E, MOVE_GREEN);
}

static void meridian_draw(lv_event_t *event)
{
    lv_layer_t *layer = lv_event_get_layer(event);
    int x, y;
    center_of(lv_event_get_target(event), &x, &y);
    int minute = lv_subject_get_int(&subj_watch_minute);
    arc(layer, x, y, 157, 208, 332, 7, 0x294170);
    if (minute >= 0) {
        arc(layer, x, y, 157, 208, 208 + minute * 124 / 1440, 7, MOVE_BLUE);
    }
}

static void meridian(lv_obj_t *face)
{
    base(face, 0x0C1932);
    lv_obj_add_event_cb(face, meridian_draw, LV_EVENT_DRAW_MAIN, NULL);
    lv_subject_add_observer_obj(&subj_watch_minute, redrawn, face, NULL);
    date_line(face, MOVE_BLUE, -106);
    value(face, &subj_time, &HPI_FONT_HERO, MOVE_TEXT, 0, -19);
    value(face, &subj_ampm, &HPI_FONT_LABEL, MOVE_BLUE, 0, 33);
    move_box(face, 158, 2, 0, 66, 1, MOVE_LINE);
    lv_obj_t *battery = move_label(face, "", &HPI_FONT_VALUE, MOVE_ICE,
                                  LV_ALIGN_CENTER, 0, 98);
    hpi_ui_bind_batt_pct(battery);
}

void hpi_face_build_layout(lv_obj_t *face, int id)
{
    switch (id) {
    case HPI_FACE_MINIMAL: minimal(face); break;
    case HPI_FACE_ORBIT:
        base(face, 0x040302);
        hpi_face_build_analog(face, false);
        break;
    case HPI_FACE_SPLIT:
        base(face, 0x090E09);
        hpi_face_build_split(face, false);
        break;
    case HPI_FACE_PULSE: pulse(face); break;
    case HPI_FACE_STRIDE: stride(face); break;
    case HPI_FACE_VITALS: vitals(face); break;
    case HPI_FACE_MERIDIAN: meridian(face); break;
    default: digital(face); break;
    }
}
