/* SPDX-License-Identifier: MIT */
#include <lvgl.h>
#include "ui/hpi_reference_ui.h"

void hpi_activity_monitor_into(lv_obj_t *parent)
{
    hpi_reference_steps(parent);
}
