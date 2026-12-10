/* SPDX-License-Identifier: MIT */
#include <zephyr/kernel.h>
#include <lvgl.h>
#include <string.h>

#include "hpi_watch_faces.h"
#include "hpi_user_settings_api.h"
#include "health/hpi_health_store.h"
#include "hpi_common_types.h"
#include "ui/hpi_r0_theme.h"
#include "ui/hpi_reference_ui.h"
#include "ui/hpi_surface.h"
#include "ui/hpi_ui_subjects.h"
#include "ui/move_ui.h"

static lv_obj_t *gallery;
static lv_obj_t *preview;
static lv_obj_t *face_title;
static lv_obj_t *apply_label;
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
    if (preview_id == HPI_FACE_ORBIT) {
        hpi_face_build_analog_preview(preview);
    } else {
        hpi_face_build_layout(preview, preview_id);
    }
    lv_label_set_text(face_title, hpi_face_name(preview_id));
    lv_label_set_text(apply_label, preview_id == hpi_v2_face_get() ? "Done" : "Use face");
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

    lv_obj_t *blocker = lv_obj_create(gallery);
    lv_obj_remove_style_all(blocker);
    lv_obj_set_size(blocker, lv_pct(100), lv_pct(100));
    lv_obj_remove_flag(blocker, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(blocker, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t *header = move_box(gallery, 160, 39, 0, -155, 0, MOVE_BG);
    face_title = move_label(header, "", &inter_move_29, MOVE_TEXT, LV_ALIGN_CENTER, 0, 0);
    move_button(gallery, MOVE_ICON_CHEVRON_LEFT, &symbols_move_38, 46, 47, -153, 0,
                MOVE_BG, MOVE_MUTED, step_face, (void *)(intptr_t)-1);
    lv_obj_t *apply = move_button(gallery, NULL, NULL, 202, 55, 0, 133,
                                  MOVE_BLUE, MOVE_ON_BLUE, apply_face, NULL);
    apply_label = move_label(apply, "", &inter_move_29, MOVE_ON_BLUE, LV_ALIGN_CENTER, 0, 0);
    move_button(gallery, MOVE_ICON_CHEVRON_RIGHT, &symbols_move_38, 46, 47, 153, 0,
                MOVE_BG, MOVE_MUTED, step_face, (void *)(intptr_t)1);

    preview_id = hpi_v2_face_get();
    render_face();
    hpi_disp_set_curr_screen(SCR_SPL_FACE_PICKER);
    hpi_show_screen(gallery, dir);
}

static bool in_spots;
static int selected_spot;

void gesture_down_scr_metrics(void)
{
    hpi_load_scr_spl(in_spots ? SCR_SPL_METRICS : SCR_HOME, SCROLL_NONE, 0, 0, 0, 0);
}

void gesture_down_scr_metric_detail(void)
{
    hpi_load_scr_spl(SCR_SPL_METRICS, SCROLL_NONE, 0, 0, 0, 0);
}

static void menu_back(lv_event_t *event)
{
    ARG_UNUSED(event);
    gesture_down_scr_metrics();
}

static void open_metric(lv_event_t *event)
{
    int destination = (int)(intptr_t)lv_event_get_user_data(event);
    hpi_load_scr_spl(destination, SCROLL_NONE, destination == SCR_SPL_METRICS, 0, 0, 0);
}

static void launcher(lv_obj_t *page)
{
    static const struct {
        const char *name;
        int id;
    } entries[] = {
        {"Vitals", SCR_SPL_VITALS}, {"Activity", SCR_ACTIVITY}, {"Trends", SCR_SPL_TRENDS},
        {"Spot checks", SCR_SPL_METRICS}, {"BP trend", SCR_BPT},
    };
    move_screen_title(page, "Metrics");
    for (int i = 0; i < (int)ARRAY_SIZE(entries); i++) {
        lv_obj_t *entry = move_button(page, NULL, NULL, 287, 42, 0, -83 + i * 46,
                                       MOVE_BG, MOVE_TEXT, open_metric,
                                       (void *)(intptr_t)entries[i].id);
        lv_obj_set_style_radius(entry, 0, 0);
        move_label(entry, entries[i].name, &HPI_FONT_LABEL, MOVE_TEXT, LV_ALIGN_LEFT_MID, 11, -1);
        move_label(entry, MOVE_ICON_CHEVRON_RIGHT, &symbols_move_38, MOVE_MUTED,
                   LV_ALIGN_RIGHT_MID, -10, 0);
        if (i + 1 < (int)ARRAY_SIZE(entries)) {
            move_rule(entry, 284, 0, 19);
        }
    }
    move_button(page, SYM_BACK, &symbols_move_38, 84, 48, 0, 141,
                MOVE_BG, MOVE_TEXT, menu_back, NULL);
}

static const struct {
    const char *name;
    int screen;
} spot_checks[] = {
    {"ECG", SCR_ECG}, {"SpO\xE2\x82\x82", SCR_SPO2},
#if defined(CONFIG_HPI_GSR_SCREEN)
    {"EDA", SCR_GSR},
#endif
};

void hpi_spot_picker_step(int direction)
{
    if (!in_spots) {
        return;
    }
    int count = ARRAY_SIZE(spot_checks);
    int next = (selected_spot + direction + count) % count;
    hpi_load_scr_spl(SCR_SPL_METRICS, SCROLL_NONE, 1, next, 0, 0);
}

static void spot_arrow(lv_event_t *event)
{
    hpi_spot_picker_step((int)(intptr_t)lv_event_get_user_data(event));
}

static void start_spot(lv_event_t *event)
{
    int screen = (int)(intptr_t)lv_event_get_user_data(event);
    hpi_load_scr_spl(screen, SCROLL_NONE, 0, 0, 0, HPI_SPOT_START_ARG);
}

static void source_clicked(lv_event_t *event)
{
    ARG_UNUSED(event);
    hpi_spo2_source_set(hpi_spo2_source_get() == SPO2_SOURCE_PPG_FI ?
                       SPO2_SOURCE_PPG_WR : SPO2_SOURCE_PPG_FI);
    hpi_load_scr_spl(SCR_SPL_METRICS, SCROLL_NONE, 1, selected_spot, 0, 0);
}

static void spot_picker(lv_obj_t *page)
{
    const int screen = spot_checks[selected_spot].screen;
    move_screen_title(page, "Spot checks");
    move_label(page, spot_checks[selected_spot].name, &inter_move_56, MOVE_TEXT,
               LV_ALIGN_CENTER, 0, -80);
    if (screen == SCR_ECG) {
        hpi_reference_ecg_icon(page, 18);
    } else if (screen == SCR_SPO2) {
        move_label(page, SYM_WATER_DROP, &symbols_move_104, MOVE_GREEN, LV_ALIGN_CENTER, 0, 18);
        bool finger = hpi_spo2_source_get() == SPO2_SOURCE_PPG_FI;
        move_button(page, finger ? "Finger" : "Wrist", &HPI_FONT_LABEL, 99, 35, 0, 82,
                    MOVE_BG, MOVE_MUTED, source_clicked, NULL);
    } else {
        move_label(page, SYM_TOUCH_APP, &symbols_move_104, MOVE_TEXT, LV_ALIGN_CENTER, 0, 19);
    }
    move_button(page, MOVE_ICON_CHEVRON_LEFT, &symbols_move_38, 45, 52, -157, -2,
                MOVE_BG, MOVE_MUTED, spot_arrow, (void *)(intptr_t)-1);
    move_button(page, MOVE_ICON_CHEVRON_RIGHT, &symbols_move_38, 45, 52, 157, -2,
                MOVE_BG, MOVE_MUTED, spot_arrow, (void *)(intptr_t)1);
    move_button(page, "Start", &inter_move_29, 204, 55, 0, 126,
                MOVE_BLUE, MOVE_TEXT, start_spot, (void *)(intptr_t)screen);
}

void draw_scr_metrics(enum scroll_dir dir, uint32_t mode, uint32_t choice,
                       uint32_t arg3, uint32_t arg4)
{
    ARG_UNUSED(arg3);
    ARG_UNUSED(arg4);
    in_spots = mode != 0;
    selected_spot = choice < ARRAY_SIZE(spot_checks) ? choice : 0;
    lv_obj_t *page = move_page();
    if (in_spots) {
        spot_picker(page);
    } else {
        launcher(page);
    }
    hpi_disp_set_curr_screen(SCR_SPL_METRICS);
    hpi_show_screen(page, dir);
}

static void trend_selected(lv_event_t *event)
{
    uint32_t selected = (uint32_t)(uintptr_t)lv_event_get_user_data(event);
    hpi_load_scr_spl(SCR_SPL_TRENDS, SCROLL_NONE, selected, 0, 0, 0);
}

void draw_scr_trends(enum scroll_dir dir, uint32_t metric, uint32_t a2, uint32_t a3, uint32_t a4)
{
    ARG_UNUSED(a2);
    ARG_UNUSED(a3);
    ARG_UNUSED(a4);
    static const struct {
        const char *title;
        const char *tab;
        const char *unit;
        uint8_t id;
        lv_subject_t *subject;
    } fields[] = {
        {"Trends", "Heart", "bpm", HPI_HS_T_HR, &subj_hr},
        {"Skin temp", "Temp", "", HPI_HS_T_SKIN_TEMP, &subj_temp},
        {"HRV", "HRV", "ms", HPI_HS_T_HRV_SDNN, &subj_hrv},
    };
    if (metric >= ARRAY_SIZE(fields)) {
        metric = 0;
    }
    lv_obj_t *page = move_page();
    move_screen_title(page, fields[metric].title);
    if (metric == 0) {
        move_label(page, "Heart rate", &HPI_FONT_LABEL, MOVE_MUTED, LV_ALIGN_CENTER, 0, -110);
    }
    lv_obj_t *hero = lv_obj_create(page);
    lv_obj_remove_style_all(hero);
    lv_obj_remove_flag(hero, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(hero, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_align(hero, LV_ALIGN_CENTER, 0, -52);
    lv_obj_set_flex_flow(hero, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(hero, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(hero, 8, 0);
    lv_obj_t *reading = move_label(hero, "--", &inter_move_112, MOVE_TEXT, LV_ALIGN_CENTER, 0, 0);
    hpi_ui_bind_label(reading, fields[metric].subject);
    const char *unit = fields[metric].unit;
    if (metric == 1) {
        unit = hpi_user_settings_get_temp_unit() == 0 ? "\xC2\xB0" "C" : "\xC2\xB0" "F";
    }
    lv_obj_t *suffix = move_label(hero, unit, &inter_move_29, MOVE_MUTED, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_pad_top(suffix, 27, 0);
    hpi_reference_history(page, fields[metric].id, 0, 32);
    move_rule(page, 306, 0, 72);
    for (int i = 0; i < (int)ARRAY_SIZE(fields); i++) {
        int x = (i - 1) * 103;
        move_button(page, fields[i].tab, &HPI_FONT_LABEL, 91, 42, x, 96, MOVE_BG,
                    (uint32_t)i == metric ? MOVE_TEXT : MOVE_MUTED,
                    trend_selected, (void *)(uintptr_t)i);
        if ((uint32_t)i == metric) {
            move_box(page, 55, 6, x, 118, 3, MOVE_BLUE);
        }
    }
    hpi_reference_metric_back(page);
    hpi_disp_set_curr_screen(SCR_SPL_TRENDS);
    hpi_show_screen(page, dir);
}

void draw_scr_vitals(enum scroll_dir dir, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t a4)
{
    ARG_UNUSED(a1);
    ARG_UNUSED(a2);
    ARG_UNUSED(a3);
    ARG_UNUSED(a4);
    lv_obj_t *page = move_page();
    hpi_face_build_layout(page, HPI_FACE_VITALS);
    hpi_disp_set_curr_screen(SCR_SPL_VITALS);
    hpi_show_screen(page, dir);
}
