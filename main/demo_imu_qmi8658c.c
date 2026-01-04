/*
 * Manage the QMI8658C 6-DOF IMU
 *
 * SPDX-License-Identifier: CC0-1.0
 */

#include "lvgl.h"

static lv_obj_t *meter;
static lv_obj_t * btn;
static lv_disp_rot_t rotation = LV_DISP_ROT_NONE;

static void set_value(void *indic, int32_t v)
{
    lv_meter_set_indicator_end_value(meter, indic, v);
}
