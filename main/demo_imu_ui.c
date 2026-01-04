/*
 * SPDX-FileCopyrightText: 2021-2022 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: CC0-1.0
 */

// This demo UI is adapted from LVGL official example: https://docs.lvgl.io/master/widgets/extra/meter.html#simple-meter

#include "lvgl.h"
#include <stdio.h>

static const char ACCEL_TEXT[] = "Accel";
static const char GYRO_TEXT[] = "Rotation";
static const char X_TEXT[] = "X:";
static const char Y_TEXT[] = "Y:";
static const char Z_TEXT[] = "Z:";
static lv_obj_t *label_accel;
static lv_obj_t *label_accel_x;
static lv_obj_t *accel_x;
static lv_obj_t *label_accel_y;
static lv_obj_t *accel_y;
static lv_obj_t *label_accel_z;
static lv_obj_t *accel_z;
static lv_obj_t *label_gyro;
static lv_obj_t *label_gyro_x;
static lv_obj_t *gyro_x;
static lv_obj_t *label_gyro_y;
static lv_obj_t *gyro_y;
static lv_obj_t *label_gyro_z;
static lv_obj_t *gyro_z;
static lv_obj_t *temp;
static lv_obj_t *timestamp;
static lv_obj_t *btn;
static lv_disp_rot_t rotation = LV_DISP_ROT_NONE;

static void set_value(void *indic, int32_t v)
{
    lv_bar_set_value(indic, v, LV_ANIM_OFF);
    lv_bar_set_value(accel_y, (v / 2) + 8, LV_ANIM_OFF); 
    lv_bar_set_value(accel_z, -2 * v / 3, LV_ANIM_OFF);
}

// static void btn_cb(lv_event_t * e)
// {
//     lv_disp_t *disp = lv_event_get_user_data(e);
//     rotation++;
//     if (rotation > LV_DISP_ROT_270) {
//         rotation = LV_DISP_ROT_NONE;
//     }
//     lv_disp_set_rotation(disp, rotation);
// }

void set_accel_values(int16_t xval, int16_t yval, int16_t zval) {
    lv_bar_set_value(accel_x, xval, LV_ANIM_OFF);
    lv_bar_set_value(accel_y, yval, LV_ANIM_OFF); 
    lv_bar_set_value(accel_z, zval, LV_ANIM_OFF);
}

void set_gyro_values(int16_t xval, int16_t yval, int16_t zval) {
    lv_bar_set_value(gyro_x, xval, LV_ANIM_OFF);
    lv_bar_set_value(gyro_y, yval, LV_ANIM_OFF); 
    lv_bar_set_value(gyro_z, zval, LV_ANIM_OFF);
}

void set_temp_value(int16_t temp_val, uint16_t ts_low_val, uint16_t ts_high_val) {
    char buffer[20];
    int half = (temp_val % 2) ? 5 : 0;
    sprintf(buffer, "%d.%d°C", temp_val / 2, half);
    lv_label_set_text(temp, buffer);
    sprintf(buffer, "0x%02X%04X", ts_high_val, ts_low_val);
    lv_label_set_text(timestamp, buffer);
}

void demo_ui(lv_disp_t *disp)
{
    lv_obj_t *scr = lv_disp_get_scr_act(disp);

    label_accel = lv_label_create(scr);
    lv_obj_set_pos(label_accel, 45, 55);
    lv_obj_set_width(label_accel, 70);
    lv_obj_set_style_text_align(label_accel, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(label_accel, &lv_font_montserrat_18, 0);
    lv_label_set_text_static(label_accel, ACCEL_TEXT);

    label_accel_x = lv_label_create(scr);
    lv_obj_set_pos(label_accel_x, 29, 90);
    lv_label_set_text_static(label_accel_x, X_TEXT);
    // lv_obj_set_size(label_accel_y, 25, 25);
    // lv_obj_align(label_accel_x, LV_ALIGN_CENTER, 0, 0);
    accel_x = lv_bar_create(scr);
    lv_obj_set_pos(accel_x, 45, 88);
    lv_obj_set_size(accel_x, 70, 18);
    lv_bar_set_range(accel_x, -22, 22);
    lv_bar_set_mode(accel_x, LV_BAR_MODE_SYMMETRICAL);
    lv_bar_set_value(accel_x, 0, LV_ANIM_OFF);

    label_accel_y = lv_label_create(scr);
    lv_obj_set_pos(label_accel_y, 29, 116);
    lv_label_set_text_static(label_accel_y, Y_TEXT);
    // lv_obj_set_size(label_accel_y, 25, 25);
    // lv_obj_align(label_accel_y, LV_ALIGN_CENTER, 0, 0);
    accel_y = lv_bar_create(scr);
    lv_obj_set_pos(accel_y, 45, 115);
    lv_obj_set_size(accel_y, 70, 18);
    lv_bar_set_range(accel_y, -22, 22);
    lv_bar_set_mode(accel_y, LV_BAR_MODE_SYMMETRICAL);
    lv_bar_set_value(accel_y, 0, LV_ANIM_OFF);

    label_accel_z = lv_label_create(scr);
    lv_obj_set_pos(label_accel_z, 29, 144);
    lv_label_set_text_static(label_accel_z, Z_TEXT);
    // lv_obj_set_size(label_accel_z, 25, 25);
    // lv_obj_align(label_accel_z, LV_ALIGN_CENTER, 0, 0);
    accel_z = lv_bar_create(scr);
    lv_obj_set_pos(accel_z, 45, 142);
    lv_obj_set_size(accel_z, 70, 18);
    lv_bar_set_range(accel_z, -22, 22);
    lv_bar_set_mode(accel_z, LV_BAR_MODE_SYMMETRICAL);
    lv_bar_set_value(accel_z, 0, LV_ANIM_OFF);

    label_gyro = lv_label_create(scr);
    lv_obj_set_pos(label_gyro, 120, 55);
    lv_obj_set_width(label_gyro, 90);
    lv_obj_set_style_text_align(label_gyro, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(label_gyro, &lv_font_montserrat_18, 0);
    lv_label_set_text_static(label_gyro, GYRO_TEXT);

    label_gyro_x = lv_label_create(scr);
    lv_obj_set_pos(label_gyro_x, 120, 90);
    lv_label_set_text_static(label_gyro_x, X_TEXT);
    // lv_obj_set_size(label_gyro_x, 25, 25);
    // lv_obj_align(label_gyro_x, LV_ALIGN_CENTER, 0, 0);
    gyro_x = lv_bar_create(scr);
    lv_obj_set_pos(gyro_x, 136, 88);
    lv_obj_set_size(gyro_x, 70, 18);
    lv_bar_set_range(gyro_x, -260, 260);
    lv_bar_set_mode(gyro_x, LV_BAR_MODE_SYMMETRICAL);
    lv_bar_set_value(gyro_x, 0, LV_ANIM_OFF);

    label_gyro_y = lv_label_create(scr);
    lv_obj_set_pos(label_gyro_y, 120, 116);
    lv_label_set_text_static(label_gyro_y, Y_TEXT);
    // lv_obj_set_size(label_gyro_y, 25, 25);
    // lv_obj_align(label_gyro_y, LV_ALIGN_CENTER, 0, 0);
    gyro_y = lv_bar_create(scr);
    lv_obj_set_pos(gyro_y, 136, 115);
    lv_obj_set_size(gyro_y, 70, 18);
    lv_bar_set_range(gyro_y, -260, 260);
    lv_bar_set_mode(gyro_y, LV_BAR_MODE_SYMMETRICAL);
    lv_bar_set_value(gyro_y, 0, LV_ANIM_OFF);

    label_gyro_z = lv_label_create(scr);
    lv_obj_set_pos(label_gyro_z, 120, 144);
    lv_label_set_text_static(label_gyro_z, Z_TEXT);
    // lv_obj_set_size(label_gyro_z, 25, 25);
    // lv_obj_align(label_gyro_z, LV_ALIGN_CENTER, 0, 0);
    gyro_z = lv_bar_create(scr);
    lv_obj_set_pos(gyro_z, 136, 142);
    lv_obj_set_size(gyro_z, 70, 18);
    lv_bar_set_range(gyro_z, -260, 260);
    lv_bar_set_mode(gyro_z, LV_BAR_MODE_SYMMETRICAL);
    lv_bar_set_value(gyro_z, 0, LV_ANIM_OFF);

    temp = lv_label_create(scr);
    lv_obj_set_pos(temp, 70, 170);
    lv_obj_set_width(temp, 100);
    lv_obj_set_style_text_align(temp, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(temp, &lv_font_montserrat_18, 0);
    timestamp = lv_label_create(scr);
    lv_obj_set_pos(timestamp, 60, 195);
    lv_obj_set_width(timestamp, 120);
    lv_obj_set_style_text_align(timestamp, LV_TEXT_ALIGN_LEFT, 0);
    lv_obj_set_style_text_font(timestamp, &lv_font_montserrat_18, 0);

    // /*Add a scale first*/
    // lv_meter_scale_t *scale = lv_meter_add_scale(meter);
    // lv_meter_set_scale_ticks(meter, scale, 41, 2, 10, lv_palette_main(LV_PALETTE_GREY));
    // lv_meter_set_scale_major_ticks(meter, scale, 8, 4, 15, lv_color_black(), 10);

    // lv_meter_indicator_t *indic;

    // /*Add a blue arc to the start*/
    // indic = lv_meter_add_arc(meter, scale, 3, lv_palette_main(LV_PALETTE_BLUE), 0);
    // lv_meter_set_indicator_start_value(meter, indic, 0);
    // lv_meter_set_indicator_end_value(meter, indic, 20);

    // /*Make the tick lines blue at the start of the scale*/
    // indic = lv_meter_add_scale_lines(meter, scale, lv_palette_main(LV_PALETTE_BLUE), lv_palette_main(LV_PALETTE_BLUE), false, 0);
    // lv_meter_set_indicator_start_value(meter, indic, 0);
    // lv_meter_set_indicator_end_value(meter, indic, 20);

    // /*Add a red arc to the end*/
    // indic = lv_meter_add_arc(meter, scale, 3, lv_palette_main(LV_PALETTE_RED), 0);
    // lv_meter_set_indicator_start_value(meter, indic, 80);
    // lv_meter_set_indicator_end_value(meter, indic, 100);

    // /*Make the tick lines red at the end of the scale*/
    // indic = lv_meter_add_scale_lines(meter, scale, lv_palette_main(LV_PALETTE_RED), lv_palette_main(LV_PALETTE_RED), false, 0);
    // lv_meter_set_indicator_start_value(meter, indic, 80);
    // lv_meter_set_indicator_end_value(meter, indic, 100);

    // /*Add a needle line indicator*/
    // indic = lv_meter_add_needle_line(meter, scale, 4, lv_palette_main(LV_PALETTE_GREY), -10);

    // btn = lv_btn_create(scr);
    // lv_obj_t * lbl = lv_label_create(btn);
    // lv_label_set_text_static(lbl, LV_SYMBOL_REFRESH" ROTATE");
    // lv_obj_align(btn, LV_ALIGN_BOTTOM_LEFT, 30, -30);
    // /*Button event*/
    // lv_obj_add_event_cb(btn, btn_cb, LV_EVENT_CLICKED, disp);

    /*Create an animation to set the value*/
    // lv_anim_t a;
    // lv_anim_init(&a);
    // lv_anim_set_exec_cb(&a, set_value);
    // lv_anim_set_var(&a, accel_x);
    // lv_anim_set_values(&a, -20, 20);
    // lv_anim_set_time(&a, 2000);
    // lv_anim_set_repeat_delay(&a, 100);
    // lv_anim_set_playback_time(&a, 500);
    // lv_anim_set_playback_delay(&a, 100);
    // lv_anim_set_repeat_count(&a, LV_ANIM_REPEAT_INFINITE);
    // lv_anim_start(&a);
}
