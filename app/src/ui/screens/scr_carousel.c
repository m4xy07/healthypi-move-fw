/*
 * HealthyPi Move
 *
 * SPDX-License-Identifier: MIT
 * Copyright (c) 2025 Protocentral Electronics
 *
 * P6 metric carousel: a single lv_tileview. Tile 0 is the watch face; tiles
 * 1..N are accent-coded metric tiles from one generic template. Every value is
 * bound to an lv_subject (P6 step A) - there is no poll timer or per-screen
 * update function; the display thread pushes the subjects and each bound label
 * updates itself only when its value changes.
 */

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <lvgl.h>
#include <stdio.h>
#include <string.h>

#include "ui/move_ui.h"
#include "hpi_watch_faces.h"
#include "ui/hpi_ui_subjects.h"
#include "ui/hpi_ui_typescale.h"
#include "ui/hpi_r0_theme.h"
#include "ui/hpi_surface.h"

LOG_MODULE_REGISTER(hpi_disp_scr_carousel, LOG_LEVEL_DBG);

lv_obj_t *scr_carousel = NULL;
static lv_obj_t *carousel_tv = NULL;

/* Lazy tile content: empty tile shells are always created; monitor widgets are
 * populated on first visit. Building every heavy tile at once OOM'd LVGL
 * (lv_draw_label ASSERT_MALLOC) after the placeholder fill-in. */
static lv_obj_t *carousel_tiles[1 + 8]; /* home + M_COUNT metrics */
static uint16_t carousel_built_mask;   /* bit 0 = home, bit (i+1) = metric i */

static int built_face;

/* metric tiles — the v2 handoff swipe order:
 * Home · HR · ECG · SpO2 · BP · Temp · Activity · Stress · EDA.
 * A Recovery tile (H6 readiness) used to be appended here as an undesigned
 * placeholder; removed until it has a design. The readiness score itself is
 * still computed in the health store and shipped to the app over HS sync —
 * only the on-watch tile is gone. */
enum { M_HR, M_ECG, M_SPO2, M_BPT, M_TEMP, M_ACTIVITY, M_HRV, M_GSR, M_COUNT };

struct metric_desc {
    const char *title;
    uint32_t accent;
    const char *unit;
    int action;   /* SCR_SPL_* to open on tap, or -1 */
};

/* `accent` is read ONLY by build_metric_tile() below, and populate_metric_tile()
 * returns into a dedicated monitor for every metric — so with the Recovery tile
 * gone, the only way to reach it is M_GSR with CONFIG_HPI_GSR_SCREEN off. These
 * values are therefore effectively unrendered, but they were a second,
 * off-palette color set (rose/emerald/amber-400/violet-400/green-400, i.e. raw
 * Tailwind) that disagreed with the live screens and kept getting copied.
 * Every entry now names the token its live screen actually uses.
 * (Accent-following screens call hpi_accent_rgb() at build time; V2_ACCENT is the
 * default and the only value valid in a static initializer.) */
static const struct metric_desc metrics[M_COUNT] = {
    [M_HR]       = {"HR",   V2_ACCENT, "BPM",  -1},
    [M_ECG]      = {"ECG",  HPI_ECG_ACCENT, "BPM",  -1},   /* see theme header: pending retheme */
    [M_SPO2]     = {"SpO2", V2_SPO2, "%",    -1},   /* v2 idle tile owns the source toggle + START */
    [M_TEMP]     = {"Temp", V2_ACCENT, "",     -1},
    [M_ACTIVITY] = {"Activity", V2_GREEN, "", -1},
    [M_HRV]      = {"HRV",  V2_INDIGO, "ms",   -1},   /* continuous PPG HRV/stress: no tap-to-measure */
    [M_BPT]      = {"BP",   V2_BP,  "mmHg", -1},   /* v2 idle tile owns MEASURE */
    [M_GSR]      = {"EDA",  V2_EDA, "uS",   -1},   /* v2 idle tile owns MEASURE */
};

/* idx -> subject (see hpi_ui_subjects.c) */
static lv_subject_t *const metric_subj[M_COUNT] = {
    [M_HR] = &subj_hr, [M_SPO2] = &subj_spo2, [M_ECG] = &subj_ecg, [M_TEMP] = &subj_temp,
    [M_ACTIVITY] = &subj_steps, [M_BPT] = &subj_bp, [M_HRV] = &subj_hrv, [M_GSR] = &subj_gsr,
};

extern lv_style_t style_numeric_large;

static void carousel_delete_cb(lv_event_t *e)
{
    ARG_UNUSED(e);
    scr_carousel = NULL;
    carousel_tv = NULL;
    carousel_built_mask = 0;
    for (int i = 0; i < (int)(sizeof(carousel_tiles) / sizeof(carousel_tiles[0])); i++) {
        carousel_tiles[i] = NULL;
    }
}

/* Drop the cached carousel so the next show rebuilds it fresh - used after a
 * settings change (watch face / accent / units) so the new look takes effect. */
void hpi_carousel_rebuild(void)
{
    if (scr_carousel != NULL) {
        lv_obj_del(scr_carousel);   /* delete cb clears scr_carousel + carousel_tv */
    }
}

static void metric_tap_cb(lv_event_t *e)
{
    int idx = (int)(intptr_t)lv_event_get_user_data(e);
    if (idx >= 0 && idx < M_COUNT && metrics[idx].action >= 0) {
        hpi_load_scr_spl(metrics[idx].action, SCROLL_UP, SCR_HOME, 0, 0, 0);
    }
}

static void home_timevalid_cb(lv_observer_t *observer, lv_subject_t *subject)
{
    lv_obj_t *label = lv_observer_get_target_obj(observer);
    const char *hint = lv_subject_get_int(subject) >= 0 ? "" : "Set time in app";
    if (strcmp(lv_label_get_text(label), hint) != 0) {
        lv_label_set_text(label, hint);
    }
}

static void populate_metric_tile(lv_obj_t *tile, int idx)
{
    /* R2: HR is a full swipe-native monitor built from the template (no tap-in). */
    if (idx == M_HR) {
        hpi_hr_monitor_into(tile);
        return;
    }
    /* SpO2 is a spot check with its own Start/Stop control (no tile tap). */
    if (idx == M_SPO2) {
        hpi_spo2_monitor_into(tile);
        return;
    }
    /* Temp + Activity are passive (subject-bound), no measurement flow. */
    if (idx == M_TEMP) {
        hpi_temp_monitor_into(tile);
        return;
    }
    if (idx == M_ACTIVITY) {
        hpi_activity_monitor_into(tile);
        return;
    }
    /* ECG is a spot check with its own Start/Stop control (no tile tap). */
    if (idx == M_ECG) {
        hpi_ecg_monitor_into(tile);
        return;
    }
    /* BP + EDA are v2 idle tiles with their own MEASURE button that launches
     * the finger / GSR capture flow (no tile tap). */
    if (idx == M_BPT) {
        hpi_bpt_monitor_into(tile);
        return;
    }
#if defined(CONFIG_HPI_GSR_SCREEN)
    if (idx == M_GSR) {
        hpi_eda_monitor_into(tile);
        return;
    }
    /* With GSR disabled the EDA tile falls through to the generic subject-bound
     * layout (last stored value, no MEASURE button) rather than rendering an
     * empty tile through the no-op stub. */
#endif
    /* HRV/Stress stays tappable to reach its measure flow (for now). */
    if (idx == M_HRV) {
        lv_obj_add_flag(tile, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(tile, metric_tap_cb, LV_EVENT_CLICKED, (void *)(intptr_t)idx);
        hpi_stress_monitor_into(tile);
        return;
    }

    lv_obj_add_flag(tile, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(tile, metric_tap_cb, LV_EVENT_CLICKED, (void *)(intptr_t)idx);

    lv_obj_t *title = lv_label_create(tile);
    lv_label_set_text(title, metrics[idx].title);
    lv_obj_align(title, LV_ALIGN_CENTER, 0, -96);
    lv_obj_set_style_text_color(title, lv_color_hex(metrics[idx].accent), LV_PART_MAIN);
    lv_obj_set_style_text_font(title, &FONT_TITLE, LV_PART_MAIN);

    lv_obj_t *val = lv_label_create(tile);
    lv_label_set_text(val, "--");
    lv_obj_align(val, LV_ALIGN_CENTER, 0, -18);
    /* style_numeric_large is rubik_500_32, NOT the 88 px hero bin the handoff
     * specifies for a metric's primary value. Only the GSR-disabled fallback
     * reaches this path now, so fixing it is deferred with that build variant.
     * (The comment here used to say "Inter 80 hero" — that font is long gone.) */
    lv_obj_add_style(val, &style_numeric_large, LV_PART_MAIN);
    lv_obj_set_style_text_color(val, lv_color_hex(metrics[idx].accent), LV_PART_MAIN);
    if (idx == M_BPT) {
        lv_obj_set_style_text_font(val, &FONT_HERO_DUAL, LV_PART_MAIN);  /* "120/80" */
    }
    hpi_ui_bind_label(val, metric_subj[idx]);   /* observer binding */

    if (metrics[idx].unit[0] != '\0') {
        lv_obj_t *unit = lv_label_create(tile);
        lv_label_set_text(unit, metrics[idx].unit);
        lv_obj_align(unit, LV_ALIGN_CENTER, 0, 34);
        lv_obj_set_style_text_color(unit, lv_color_hex(V2_MUTED), LV_PART_MAIN);
        lv_obj_set_style_text_font(unit, &FONT_UNIT, LV_PART_MAIN);
    }

    if (metrics[idx].action >= 0) {
        lv_obj_t *hint = lv_label_create(tile);
        lv_label_set_text(hint, "tap to measure");
        lv_obj_align(hint, LV_ALIGN_CENTER, 0, 120);
        lv_obj_set_style_text_color(hint, lv_color_hex(V2_MUTED), LV_PART_MAIN);
        lv_obj_set_style_text_font(hint, &FONT_CAPTION, LV_PART_MAIN);
    }
}

static void face_hold_cb(lv_event_t *event)
{
    ARG_UNUSED(event);
    hpi_load_scr_spl(SCR_SPL_FACE_PICKER, SCROLL_UP, SCR_HOME, 0, 0, 0);
}

static void metrics_click_cb(lv_event_t *event)
{
    ARG_UNUSED(event);
    hpi_load_scr_spl(SCR_SPL_METRICS, SCROLL_UP, 0, 0, 0, 0);
}

static void populate_home_tile(lv_obj_t *tile)
{
    built_face = hpi_v2_face_get();
    lv_obj_t *face = lv_obj_create(tile);
    lv_obj_remove_style_all(face);
    lv_obj_set_size(face, lv_pct(100), lv_pct(100));
    lv_obj_center(face);
    lv_obj_clear_flag(face, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(face, face_hold_cb, LV_EVENT_LONG_PRESSED, NULL);
    hpi_face_build_layout(face, built_face);
    move_button(face, "Metrics", &HPI_FONT_LABEL, 107, 40, 0, 145,
                MOVE_PANEL, MOVE_TEXT, metrics_click_cb, NULL);
    lv_obj_t *clock_hint = move_label(face, "", &HPI_FONT_LABEL, MOVE_ORANGE,
                                      LV_ALIGN_CENTER, 0, -161);
    lv_subject_add_observer_obj(&subj_watch_minute, home_timevalid_cb, clock_hint, NULL);
}

void hpi_carousel_refresh_face(void)
{
    if (scr_carousel == NULL || lv_scr_act() != scr_carousel ||
        !(carousel_built_mask & 1u) || built_face == hpi_v2_face_get()) {
        return;
    }
    lv_obj_clean(carousel_tiles[0]);
    populate_home_tile(carousel_tiles[0]);
}

/* Build tile content on first show. tile_idx: 0 = home, 1..M_COUNT = metrics. */
static void carousel_ensure_tile(int tile_idx)
{
    if (tile_idx < 0 || tile_idx > M_COUNT) {
        return;
    }
    uint16_t bit = (uint16_t)(1u << tile_idx);
    if (carousel_built_mask & bit) {
        return;
    }
    lv_obj_t *tile = carousel_tiles[tile_idx];
    if (tile == NULL) {
        return;
    }
    if (tile_idx == 0) {
        populate_home_tile(tile);
    } else {
        populate_metric_tile(tile, tile_idx - 1);
    }
    carousel_built_mask |= bit;
    LOG_DBG("carousel: built tile %d", tile_idx);
}

/* Empty tile shell at carousel index `i`. Tiles are located by position, not by
 * child order (lv_tileview_set_tile_by_index matches on x/y), so one can be
 * deleted and recreated at the same index. */
static lv_obj_t *carousel_make_tile(int i)
{
    lv_obj_t *tile = lv_tileview_add_tile(carousel_tv, i, 0, LV_DIR_HOR);
    static const uint32_t metric_backdrops[] = {
        MOVE_BG, 0x160C19, 0x101126, 0x08172C, 0x101728,
        0x1B1017, 0x0A1814, 0x13152A, 0x08191A,
    };
    lv_obj_set_style_bg_color(tile, lv_color_hex(metric_backdrops[i]), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(tile, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_clear_flag(tile, LV_OBJ_FLAG_SCROLLABLE);
    carousel_tiles[i] = tile;
    return tile;
}

/* Tear down tile content outside [cur-1, cur+1].
 *
 * Without this the carousel accumulates: every tile the user swipes past keeps
 * its monitor (waveform buffers, arcs, bar rows, bound observers) allocated for
 * as long as the carousel lives, so the pool that a *later* screen has to fit
 * into shrinks with every swipe. Building all of them at once already OOM'd once
 * (hence the lazy build), and swiping end to end reaches the same place slowly.
 *
 * The tile is deleted and recreated rather than lv_obj_clean()'d: the monitors
 * hang their LV_EVENT_DELETE teardown on the TILE itself (hpi_spo2_monitor_into,
 * hpi_ecg_monitor_into, …), and those handlers are what null out their static
 * widget pointers. lv_obj_clean() keeps the tile alive, so they would never fire
 * and the statics would dangle into freed objects.
 *
 * MUST be called only AFTER lv_tileview_set_tile_by_index() has made `cur` the
 * active tile — the tileview holds a tile_act pointer, and deleting whatever it
 * currently points at would leave that dangling. */
static void carousel_evict_far_tiles(int cur)
{
    for (int i = 0; i <= M_COUNT; i++) {
        uint16_t bit = (uint16_t)(1u << i);
        if (!(carousel_built_mask & bit) || carousel_tiles[i] == NULL) {
            continue;
        }
        if (i >= cur - 1 && i <= cur + 1) {
            continue;
        }
        lv_obj_del(carousel_tiles[i]);
        carousel_built_mask &= (uint16_t)~bit;
        carousel_make_tile(i);
    }
}

/* Also prepare neighbors so the next swipe is cheap and not empty. */
static void carousel_ensure_neighborhood(int tile_idx)
{
    carousel_ensure_tile(tile_idx);
    if (tile_idx > 0) {
        carousel_ensure_tile(tile_idx - 1);
    }
    if (tile_idx < M_COUNT) {
        carousel_ensure_tile(tile_idx + 1);
    }
}

static int carousel_pending_tile = 0;
static int carousel_cur_tile = 0;   /* currently shown tile index (0..M_COUNT) */

/* Instant one-step tile change (dir = +1 next / -1 prev), clamped at the ends.
 * Driven by the L/R swipe gesture instead of lv_tileview's native scroll+snap,
 * which on the SPI-bound panel animates slowly and jaggedly - here the tile
 * swaps in a single frame (LV_ANIM_OFF). */
void hpi_carousel_step(int dir)
{
    if (carousel_tv == NULL) {
        return;
    }
    int next = carousel_cur_tile + dir;
    if (next < 0 || next > M_COUNT) {   /* home (0) .. last metric (M_COUNT) */
        return;                          /* clamp at ends, no wrap */
    }
    /* Leaving the ECG / EDA tile mid-measurement cancels it (a spot check is
     * attended; don't let it keep recording invisibly in the background). */
    if (carousel_cur_tile == (M_ECG + 1) && next != (M_ECG + 1)) {
        hpi_ecg_monitor_leave();
    }
    if (carousel_cur_tile == (M_GSR + 1) && next != (M_GSR + 1)) {
        hpi_eda_monitor_leave();
    }
    carousel_ensure_tile(next);
    carousel_cur_tile = next;
    lv_tileview_set_tile_by_index(carousel_tv, next, 0, LV_ANIM_OFF);
    carousel_evict_far_tiles(next);   /* only after next is the active tile */
    carousel_ensure_neighborhood(next);
}

/* Map a carousel screen id to its tile index (home = 0, metrics 1..N). */
static int carousel_tile_for_screen(int scr)
{
    switch (scr) {
    case SCR_HR:   return M_HR + 1;
    case SCR_SPO2: return M_SPO2 + 1;
    case SCR_ECG:  return M_ECG + 1;
    case SCR_TEMP: return M_TEMP + 1;
    case SCR_ACTIVITY: return M_ACTIVITY + 1;
    case SCR_BPT:  return M_BPT + 1;
    case SCR_HRV:  return M_HRV + 1;
    case SCR_GSR:  return M_GSR + 1;
    default:       return 0; /* SCR_HOME */
    }
}

/* Reverse of carousel_tile_for_screen: the screen id the active tile stands for.
 * The carousel keeps curr_screen pinned at SCR_HOME (it is one LVGL screen), so
 * anything that needs to name the tile the user is actually looking at - the
 * sleep/wake screen save, say - has to ask here. */
int hpi_carousel_curr_screen(void)
{
    switch (carousel_cur_tile - 1) {
    case M_HR:   return SCR_HR;
    case M_SPO2: return SCR_SPO2;
    case M_ECG:  return SCR_ECG;
    case M_TEMP: return SCR_TEMP;
    case M_ACTIVITY: return SCR_ACTIVITY;
    case M_BPT:  return SCR_BPT;
    case M_HRV:  return SCR_HRV;
    case M_GSR:  return SCR_GSR;
    default:     return SCR_HOME;
    }
}

/* Show the carousel with the tile for `scr` active (e.g. returning from a
 * measurement lands on that metric). All former SCR_HR..SCR_GSR loads route
 * here. */
void hpi_carousel_show(int scr, enum scroll_dir dir)
{
    /* Reclaim the screen we are leaving BEFORE building/showing this one, so a
     * fresh carousel is allocated against a reclaimed pool rather than on top of
     * the outgoing screen (see hpi_scr_release_current). Skipped when the
     * carousel is already the screen on the panel -- then this is just a tile
     * change and tearing it down would be a pointless full rebuild. */
    if (scr_carousel == NULL || lv_scr_act() != scr_carousel) {
        hpi_scr_release_current();
    }

    carousel_pending_tile = carousel_tile_for_screen(scr);
    draw_scr_carousel(dir);
}

void draw_scr_carousel(enum scroll_dir m_scroll_dir)
{
    /* P5-style cache: reuse the resident tileview instead of rebuilding. */
    if (scr_carousel != NULL) {
        hpi_disp_set_curr_screen(SCR_HOME);
        carousel_ensure_tile(carousel_pending_tile);
        carousel_cur_tile = carousel_pending_tile;
        lv_tileview_set_tile_by_index(carousel_tv, carousel_pending_tile, 0, LV_ANIM_OFF);
        carousel_evict_far_tiles(carousel_pending_tile);   /* after the tile is active */
        carousel_ensure_neighborhood(carousel_pending_tile);
        hpi_show_screen(scr_carousel, m_scroll_dir);
        return;
    }

    hpi_disp_set_curr_screen(SCR_HOME);

    scr_carousel = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(scr_carousel, lv_color_black(), LV_STATE_DEFAULT);
    lv_obj_clear_flag(scr_carousel, LV_OBJ_FLAG_SCROLLABLE);

    carousel_tv = lv_tileview_create(scr_carousel);
    lv_obj_set_size(carousel_tv, lv_pct(100), lv_pct(100));
    lv_obj_set_style_bg_color(carousel_tv, lv_color_black(), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(carousel_tv, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(carousel_tv, LV_OPA_TRANSP, LV_PART_SCROLLBAR);
    /* SPI-bound panel: the native tileview scroll+snap animation is slow and
     * jagged, so disable touch-scrolling entirely and drive tile changes
     * instantly from the L/R swipe gesture (see hpi_carousel_step). Programmatic
     * set_tile still works with scrolling off. */
    lv_obj_clear_flag(carousel_tv, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_clear_flag(carousel_tv, LV_OBJ_FLAG_SCROLL_MOMENTUM);
    lv_obj_clear_flag(carousel_tv, LV_OBJ_FLAG_SCROLL_ELASTIC);

    carousel_built_mask = 0;

    /* Empty shells for every tile; content is filled in on demand.
     * Full eager build of all monitors OOM'd the LVGL pool on first paint. */
    for (int i = 0; i <= M_COUNT; i++) {
        carousel_make_tile(i);
    }

    lv_obj_add_event_cb(scr_carousel, carousel_delete_cb, LV_EVENT_DELETE, NULL);

    /* Target tile only — NOT the neighbourhood. This build runs with the blank
     * placeholder on the panel (hpi_scr_release_current), so it is the one moment
     * the user is staring at nothing; keep it to the single tile that is about to
     * be shown. The neighbours are built by hpi_carousel_step() before the first
     * swipe lands on them, which is after a frame is already up. */
    carousel_ensure_tile(carousel_pending_tile);
    carousel_cur_tile = carousel_pending_tile;
    lv_tileview_set_tile_by_index(carousel_tv, carousel_pending_tile, 0, LV_ANIM_OFF);
    hpi_show_screen(scr_carousel, m_scroll_dir);
}
