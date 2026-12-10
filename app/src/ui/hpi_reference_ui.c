/* SPDX-License-Identifier: MIT */
#include <zephyr/kernel.h>
#include <limits.h>
#include <lvgl.h>

#include "health/hpi_health_store.h"
#include "ui/hpi_reference_ui.h"
#include "ui/hpi_r0_theme.h"
#include "ui/hpi_surface.h"
#include "ui/hpi_ui_subjects.h"
#include "ui/move_ui.h"

static void line(lv_layer_t *layer, int x1, int y1, int x2, int y2,
                 uint32_t ink, int width, bool dashed)
{
    lv_draw_line_dsc_t stroke;
    lv_draw_line_dsc_init(&stroke);
    stroke.color = lv_color_hex(ink);
    stroke.width = width;
    stroke.round_start = 1;
    stroke.round_end = 1;
    stroke.dash_width = dashed ? 4 : 0;
    stroke.dash_gap = dashed ? 4 : 0;
    stroke.p1.x = x1;
    stroke.p1.y = y1;
    stroke.p2.x = x2;
    stroke.p2.y = y2;
    lv_draw_line(layer, &stroke);
}

static uint32_t ink_for(uint8_t type)
{
    switch (type) {
    case HPI_HS_T_HR: return MOVE_PINK;
    case HPI_HS_T_SKIN_TEMP: return MOVE_ORANGE;
    case HPI_HS_T_SPO2: return MOVE_GREEN;
    case HPI_HS_T_BP_DIA: return MOVE_MUTED;
    default: return MOVE_BLUE;
    }
}

static void cached_trends(lv_obj_t *chart, struct hpi_hs_trend out[2], uint8_t types[2])
{
    uintptr_t ids = (uintptr_t)lv_obj_get_user_data(chart);
    types[0] = ids & 0xff;
    types[1] = (ids >> 8) & 0xff;
    for (int i = 0; i < 2; i++) {
        out[i] = (struct hpi_hs_trend){0};
        if (types[i] != 0) {
            hpi_hs_trend_get(types[i], &out[i]);
        }
    }
}

static void history_draw(lv_event_t *event)
{
    lv_layer_t *layer = lv_event_get_layer(event);
    lv_obj_t *chart = lv_event_get_target(event);
    struct hpi_hs_trend trend[2];
    uint8_t type[2];
    cached_trends(chart, trend, type);
    int lo = INT_MAX, hi = INT_MIN;
    for (int series = 0; series < 2; series++) {
        for (int i = 0; i < trend[series].n && i < HPI_HS_TREND_N; i++) {
            if (trend[series].valid & BIT(i)) {
                lo = MIN(lo, trend[series].mean[i]);
                hi = MAX(hi, trend[series].mean[i]);
            }
        }
    }
    if (lo == INT_MAX) {
        return;
    }
    if (hi == lo) {
        lo--;
        hi++;
    }

    lv_area_t area;
    lv_obj_get_coords(chart, &area);
    const int left = area.x1 + 7, right = area.x2 - 8;
    const int top = area.y1 + 10, bottom = area.y2 - 10;
    for (int series = 0; series < 2; series++) {
        int last_x = 0, last_y = 0;
        bool previous = false;
        const struct hpi_hs_trend *s = &trend[series];
        for (int i = 0; i < s->n && i < HPI_HS_TREND_N; i++) {
            if (!(s->valid & BIT(i))) {
                previous = false;
                continue;
            }
            int x = left + (right - left) * i / MAX(1, s->n - 1);
            int y = bottom - (bottom - top) * (s->mean[i] - lo) / (hi - lo);
            if (previous) {
                line(layer, last_x, last_y, x, y, ink_for(type[series]), 4, false);
            } else {
                line(layer, x - 1, y, x + 1, y, ink_for(type[series]), 4, false);
            }
            last_x = x;
            last_y = y;
            previous = true;
        }
        if (series == 0 && type[1] == 0 && s->valid != 0) {
            line(layer, last_x, last_y, last_x, area.y2 - 3, MOVE_BLUE, 2, true);
            line(layer, last_x - 1, last_y, last_x + 1, last_y, MOVE_BLUE, 12, false);
        }
    }
}

static void history_changed(lv_observer_t *observer, lv_subject_t *subject)
{
    ARG_UNUSED(subject);
    lv_obj_t *chart = lv_observer_get_target_obj(observer);
    struct hpi_hs_trend trend[2];
    uint8_t type[2];
    cached_trends(chart, trend, type);
    lv_obj_t *placeholder = lv_observer_get_user_data(observer);
    if ((trend[0].valid | trend[1].valid) == 0) {
        lv_obj_remove_flag(placeholder, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(placeholder, LV_OBJ_FLAG_HIDDEN);
    }
    lv_obj_invalidate(chart);
}

void hpi_reference_history(lv_obj_t *parent, uint8_t first, uint8_t second, int y)
{
    lv_obj_t *chart = move_box(parent, 340, 77, 0, y, 0, MOVE_BG);
    lv_obj_set_user_data(chart, (void *)(uintptr_t)(first | (second << 8)));
    lv_obj_t *placeholder = move_label(chart, "No history yet", &HPI_FONT_LABEL, MOVE_MUTED,
                                       LV_ALIGN_CENTER, 0, 0);
    lv_obj_add_event_cb(chart, history_draw, LV_EVENT_DRAW_MAIN, NULL);
    lv_subject_add_observer_obj(&subj_watch_minute, history_changed, chart, placeholder);
}

static unsigned parse_steps(const char *text)
{
    unsigned steps = 0;
    for (; *text != '\0' && steps < 1000000; text++) {
        if (*text >= '0' && *text <= '9') {
            steps = steps * 10 + (*text - '0');
        }
    }
    return steps;
}

static void steps_changed(lv_observer_t *observer, lv_subject_t *subject)
{
    lv_obj_t *track = lv_observer_get_target_obj(observer);
    lv_obj_t *distance = lv_observer_get_user_data(observer);
    unsigned steps = parse_steps(lv_subject_get_string(subject));
    for (int i = 0; i < 10; i++) {
        lv_obj_t *segment = lv_obj_get_child(track, i);
        uint32_t ink = steps >= (unsigned)(i + 1) * 1000 ? MOVE_BLUE : MOVE_LINE;
        lv_obj_set_style_bg_color(segment, lv_color_hex(ink), 0);
        bool partial = steps / 1000 == (unsigned)i && steps % 1000 != 0;
        lv_obj_t *fill = lv_obj_get_child(segment, 0);
        if (partial) {
            lv_obj_set_height(fill, MAX(1, 38 * (steps % 1000) / 1000));
            lv_obj_align(fill, LV_ALIGN_BOTTOM_MID, 0, 0);
            lv_obj_remove_flag(fill, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(fill, LV_OBJ_FLAG_HIDDEN);
        }
    }
    if (lv_subject_get_string(subject)[0] == '-') {
        lv_label_set_text(distance, "-- mi");
    } else {
        unsigned tenths = steps * 4735ULL / 1000000;
        lv_label_set_text_fmt(distance, "%u.%u mi", tenths / 10, tenths % 10);
    }
}

void hpi_reference_steps(lv_obj_t *parent)
{
    move_screen_title(parent, "Activity");
    lv_obj_t *count = move_label(parent, "--", &inter_move_112, MOVE_TEXT,
                                 LV_ALIGN_CENTER, 0, -63);
    hpi_ui_bind_label(count, &subj_steps);
    move_label(parent, "of 10,000 steps", &inter_move_29, MOVE_MUTED, LV_ALIGN_CENTER, 0, 1);
    lv_obj_t *track = move_box(parent, 306, 44, 0, 63, 0, MOVE_BG);
    for (int i = 0; i < 10; i++) {
        lv_obj_t *segment = move_box(track, 23, 38, -139 + 31 * i, 0, 5, MOVE_LINE);
        move_box(segment, 23, 1, 0, 0, 4, MOVE_BLUE);
    }
    lv_obj_t *distance = move_label(parent, "-- mi", &inter_move_29, MOVE_MUTED,
                                    LV_ALIGN_CENTER, 0, 114);
    lv_subject_add_observer_obj(&subj_steps, steps_changed, track, distance);
    hpi_reference_dots(parent, 2);
}

static void ecg_symbol_draw(lv_event_t *event)
{
    static const int pts[][2] = {{0, 63}, {53, 63}, {65, 52}, {83, 71}, {105, 4},
                                 {121, 93}, {139, 59}, {155, 46}, {175, 63}, {216, 63}};
    lv_area_t bounds;
    lv_obj_get_coords(lv_event_get_target(event), &bounds);
    for (size_t i = 1; i < ARRAY_SIZE(pts); i++) {
        line(lv_event_get_layer(event), bounds.x1 + pts[i - 1][0], bounds.y1 + pts[i - 1][1],
             bounds.x1 + pts[i][0], bounds.y1 + pts[i][1], MOVE_TEXT, 6, false);
    }
}

void hpi_reference_ecg_icon(lv_obj_t *parent, int y)
{
    lv_obj_t *symbol = move_box(parent, 224, 101, 0, y, 0, MOVE_BG);
    lv_obj_add_event_cb(symbol, ecg_symbol_draw, LV_EVENT_DRAW_MAIN, NULL);
}

static void open_destination(lv_event_t *event)
{
    int page = (int)(intptr_t)lv_event_get_user_data(event);
    hpi_load_scr_spl(page, SCROLL_NONE, 0, 0, 0, 0);
}

void hpi_reference_dots(lv_obj_t *parent, int selected)
{
    static const int destinations[] = {SCR_HOME, SCR_SPL_METRICS, SCR_ACTIVITY};
    for (int i = 0; i < 3; i++) {
        lv_obj_t *tap = move_button(parent, NULL, NULL, 28, 35, (i - 1) * 29, 155,
                                    MOVE_BG, MOVE_TEXT, open_destination,
                                    (void *)(intptr_t)destinations[i]);
        move_box(tap, 13, 13, 0, 0, LV_RADIUS_CIRCLE, selected == i ? MOVE_BLUE : MOVE_LINE);
    }
}

void hpi_reference_metric_back(lv_obj_t *parent)
{
    move_button(parent, SYM_BACK, &symbols_move_38, 88, 47, 0, 140,
                MOVE_BG, MOVE_TEXT, open_destination, (void *)(intptr_t)SCR_SPL_METRICS);
}
