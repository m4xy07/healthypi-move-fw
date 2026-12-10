/* SPDX-License-Identifier: MIT */
#include <zephyr/kernel.h>
#include <lvgl.h>
#include <string.h>

#include "hpi_watch_faces.h"
#include "hpi_user_settings_api.h"
#include "ui/hpi_r0_theme.h"
#include "ui/hpi_surface.h"
#include "ui/hpi_ui_subjects.h"
#include "ui/move_ui.h"

static lv_obj_t *gallery;
static lv_obj_t *preview;
static lv_obj_t *face_title;
static lv_obj_t *apply_label;
static lv_obj_t *dots[HPI_FACE_COUNT];
static int preview_id;
static int picker_parent;
static uint32_t settings_parent;

void gesture_down_scr_face_picker(void)
{
    if (picker_parent == SCR_SPL_SETTINGS) {
        hpi_load_scr_spl(SCR_SPL_SETTINGS, SCROLL_NONE, settings_parent, MOVE_SET_DISPLAY, 0, 0);
    } else {
        hpi_load_scr_spl(picker_parent, SCROLL_NONE, 0, 0, 0, 0);
    }
}

static void close_gallery(lv_event_t *event)
{
    ARG_UNUSED(event);
    gesture_down_scr_face_picker();
}

static void gallery_deleted(lv_event_t *event)
{
    ARG_UNUSED(event);
    gallery = NULL;
    preview = NULL;
}

static void render_face(void)
{
    if (preview != NULL) {
        lv_obj_del(preview);
    }
    preview = move_box(gallery, 390, 390, 0, 0, 0, MOVE_BG);
    lv_obj_move_to_index(preview, 0);
    hpi_face_build_layout(preview, preview_id);
    lv_label_set_text(face_title, hpi_face_name(preview_id));
    lv_label_set_text(apply_label, preview_id == hpi_v2_face_get() ? "Done" : "Use face");
    for (int i = 0; i < HPI_FACE_COUNT; i++) {
        lv_obj_set_style_bg_color(dots[i], lv_color_hex(i == preview_id ? MOVE_ICE : MOVE_LINE), 0);
    }
}

void hpi_face_picker_step(int direction)
{
    if (gallery != NULL) {
        preview_id = (preview_id + direction + HPI_FACE_COUNT) % HPI_FACE_COUNT;
        render_face();
    }
}

static void step_face(lv_event_t *event)
{
    hpi_face_picker_step((int)(intptr_t)lv_event_get_user_data(event));
}

static void apply_face(lv_event_t *event)
{
    ARG_UNUSED(event);
    if (hpi_v2_face_set(preview_id) != 0) {
        lv_label_set_text(apply_label, "Retry");
        return;
    }
    hpi_load_scr_spl(SCR_HOME, SCROLL_NONE, 0, 0, 0, 0);
}

void draw_scr_face_picker(enum scroll_dir dir, uint32_t back, uint32_t arg2,
                          uint32_t arg3, uint32_t arg4)
{
    ARG_UNUSED(arg3);
    ARG_UNUSED(arg4);
    picker_parent = (back == SCR_SPL_SETTINGS || back == SCR_SPL_PULLDOWN) ? back : SCR_HOME;
    settings_parent = arg2;
    gallery = move_page();
    lv_obj_add_event_cb(gallery, gallery_deleted, LV_EVENT_DELETE, NULL);

    move_button(gallery, SYM_BACK, &HPI_FONT_ICON, 42, 37, -67, -152,
                MOVE_PANEL, MOVE_TEXT, close_gallery, NULL);
    lv_obj_t *header = move_box(gallery, 110, 36, 18, -152, 12, MOVE_PANEL);
    face_title = move_label(header, "", &HPI_FONT_LABEL, MOVE_TEXT, LV_ALIGN_CENTER, 0, 0);
    for (int i = 0; i < HPI_FACE_COUNT; i++) {
        dots[i] = move_box(gallery, 8, 4, (i * 13) - 45, 114, 2, MOVE_LINE);
    }
    move_button(gallery, "<", &inter_move_29, 47, 43, -87, 144,
                MOVE_PANEL, MOVE_TEXT, step_face, (void *)(intptr_t)-1);
    lv_obj_t *apply = move_button(gallery, NULL, NULL, 111, 43, 0, 144,
                                  MOVE_ICE, MOVE_DARK_INK, apply_face, NULL);
    apply_label = move_label(apply, "", &HPI_FONT_LABEL, MOVE_DARK_INK, LV_ALIGN_CENTER, 0, 0);
    move_button(gallery, ">", &inter_move_29, 47, 43, 87, 144,
                MOVE_PANEL, MOVE_TEXT, step_face, (void *)(intptr_t)1);

    preview_id = hpi_v2_face_get();
    render_face();
    hpi_disp_set_curr_screen(SCR_SPL_FACE_PICKER);
    hpi_show_screen(gallery, dir);
}

void gesture_down_scr_metrics(void)
{
    hpi_load_scr_spl(SCR_HOME, SCROLL_NONE, 0, 0, 0, 0);
}

static void metrics_back(lv_event_t *event)
{
    ARG_UNUSED(event);
    gesture_down_scr_metrics();
}

static void metrics_tab(lv_event_t *event)
{
    uint32_t tab = (uint32_t)(uintptr_t)lv_event_get_user_data(event);
    hpi_load_scr_spl(SCR_SPL_METRICS, SCROLL_NONE, tab, 0, 0, 0);
}

static void open_metric(lv_event_t *event)
{
    int id = (int)(intptr_t)lv_event_get_user_data(event);
    hpi_load_scr_spl(id, SCROLL_NONE, 0, 0, 0, 0);
}

static void reading_with_unit(lv_observer_t *observer, lv_subject_t *subject)
{
    lv_obj_t *label = lv_observer_get_target_obj(observer);
    const char *reading = lv_subject_get_string(subject);
    if (strcmp(reading, "--") == 0) {
        lv_label_set_text(label, reading);
    } else {
        lv_label_set_text_fmt(label, "%s%s", reading, (const char *)lv_observer_get_user_data(observer));
    }
}

void draw_scr_metrics(enum scroll_dir dir, uint32_t tab, uint32_t arg2,
                       uint32_t arg3, uint32_t arg4)
{
    ARG_UNUSED(arg2);
    ARG_UNUSED(arg3);
    ARG_UNUSED(arg4);
    static const struct {
        const char *label;
        int screen;
        uint32_t ink;
        lv_subject_t *subject;
        const char *unit;
    } entries[][4] = {
        {
            {"Heart rate", SCR_HR, MOVE_PINK, &subj_hr, " bpm"},
            {"Activity", SCR_ACTIVITY, MOVE_GREEN, &subj_steps, NULL},
            {"Skin temp", SCR_TEMP, MOVE_ORANGE, &subj_temp, NULL},
            {"HRV", SCR_HRV, MOVE_BLUE, &subj_hrv, " ms"},
        },
        {
            {"ECG", SCR_ECG, MOVE_PINK, NULL, NULL},
            {"SpO2", SCR_SPO2, MOVE_BLUE, &subj_spo2, "%"},
            {"BP trend", SCR_BPT, MOVE_BLUE, NULL, NULL},
            {"EDA", SCR_GSR, MOVE_ICE, NULL, NULL},
        },
    };
    const bool checks = tab != 0;
    lv_obj_t *page = move_page();
    move_screen_title(page, "Metrics");
    move_button(page, "Trends", &HPI_FONT_LABEL, 118, 40, -64, -86,
                checks ? MOVE_PANEL : MOVE_ICE, checks ? MOVE_TEXT : MOVE_DARK_INK, metrics_tab, NULL);
    move_button(page, "Spot checks", &HPI_FONT_LABEL, 133, 40, 67, -86,
                checks ? MOVE_ICE : MOVE_PANEL, checks ? MOVE_DARK_INK : MOVE_TEXT,
                metrics_tab, (void *)(uintptr_t)1);
    for (int i = 0; i < 4; i++) {
        int width = i == 3 ? 244 : 276;
        lv_obj_t *entry = move_button(page, NULL, NULL, width, 43, 0, -37 + i * 48,
                                       MOVE_PANEL, MOVE_TEXT, open_metric,
                                       (void *)(intptr_t)entries[checks][i].screen);
        move_box(entry, 4, 22, -(width / 2) + 14, 0, 2, entries[checks][i].ink);
        move_label(entry, entries[checks][i].label, &HPI_FONT_LABEL,
                   MOVE_TEXT, LV_ALIGN_LEFT_MID, 25, 0);
        lv_obj_t *reading = move_label(entry, ">", &HPI_FONT_LABEL,
                                       entries[checks][i].ink, LV_ALIGN_RIGHT_MID, -12, 0);
        const char *unit = entries[checks][i].unit;
        if (entries[checks][i].screen == SCR_TEMP) {
            unit = hpi_user_settings_get_temp_unit() == 0 ? "\xC2\xB0" "C" : "\xC2\xB0" "F";
        }
        if (entries[checks][i].subject != NULL) {
            if (unit == NULL) {
                hpi_ui_bind_label(reading, entries[checks][i].subject);
            } else {
                lv_subject_add_observer_obj(entries[checks][i].subject, reading_with_unit,
                                            reading, (void *)unit);
            }
        }
    }
    move_button(page, "Back", &HPI_FONT_LABEL, 89, 39, 0, 150,
                MOVE_INSET, MOVE_MUTED, metrics_back, NULL);
    hpi_disp_set_curr_screen(SCR_SPL_METRICS);
    hpi_show_screen(page, dir);
}
