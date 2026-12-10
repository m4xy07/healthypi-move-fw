/* SPDX-License-Identifier: MIT */
#ifndef HPI_REFERENCE_UI_H
#define HPI_REFERENCE_UI_H

#include <lvgl.h>

void hpi_reference_history(lv_obj_t *parent, uint8_t first, uint8_t second, int y);
void hpi_reference_steps(lv_obj_t *parent);
void hpi_reference_ecg_icon(lv_obj_t *parent, int y);
void hpi_reference_dots(lv_obj_t *parent, int selected);
void hpi_reference_metric_back(lv_obj_t *parent);

#endif
