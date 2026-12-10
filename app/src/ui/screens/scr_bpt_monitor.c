/* SPDX-License-Identifier: MIT */
#include <zephyr/kernel.h>
#include <lvgl.h>

#include "health/hpi_health_store.h"
#include "ui/hpi_reference_ui.h"
#include "ui/hpi_r0_theme.h"
#include "ui/hpi_surface.h"
#include "ui/move_ui.h"

static void bpt_check_clicked(lv_event_t *event)
{
    ARG_UNUSED(event);
    hpi_load_scr_spl(SCR_SPL_FI_SENS_WEAR, SCROLL_NONE, SCR_BPT, SCR_BPT, 0, 0);
}

static void bpt_back_clicked(lv_event_t *event)
{
    ARG_UNUSED(event);
    hpi_load_scr_spl(SCR_SPL_METRICS, SCROLL_NONE, 0, 0, 0, 0);
}

void hpi_bpt_monitor_into(lv_obj_t *parent)
{
    move_screen_title(parent, "BP trend");
    move_label(parent, "Sample history", &inter_move_29, MOVE_MUTED, LV_ALIGN_CENTER, 0, -101);
    hpi_reference_history(parent, HPI_HS_T_BP_SYS, HPI_HS_T_BP_DIA, -4);
    move_label(parent, "7 days", &inter_move_29, MOVE_MUTED, LV_ALIGN_CENTER, 0, 75);
    move_button(parent, SYM_BACK, &symbols_move_38, 55, 46, -77, 129,
                MOVE_BG, MOVE_TEXT, bpt_back_clicked, NULL);
    move_button(parent, "Measure", &HPI_FONT_LABEL, 122, 49, 32, 129,
                MOVE_BLUE, MOVE_TEXT, bpt_check_clicked, NULL);
}
