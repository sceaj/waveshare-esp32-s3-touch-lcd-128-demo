/*
 * SPDX-FileCopyrightText: 2021-2023 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: CC0-1.0
 */

/**
 * Hardware Notes for Waveshare ESP32-S3-Touch-LCD-1.28
 * 
 * TFT Display 
 * SPI Display Controller
 * Driver: GC9A01
 *   DC: GPIO08
 *   CS: GPIO09
 * SCLK: GPIO10
 * MOSI: GPIO11
 * MISO: GPIO12
 *  RST: GPIO14
 *   BL: GPIO02
 * I2C Touch Controller
 * Driver: CST816S
 * 
 * QMI8658C 6-DOF IMU
 * Address: 0x6B (SA0 is grounded)
 *  SDA: GPIO06
 *  SCL: GPIO07
 * INT1: GPIO04
 * INT2: GPIO03
 */

#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "esp_timer.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_vendor.h"
#include "esp_lcd_panel_ops.h"
#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "driver/spi_master.h"
#include "esp_err.h"
#include "esp_log.h"
#include "lvgl.h"

#if CONFIG_EXAMPLE_LCD_CONTROLLER_ILI9341
#include "esp_lcd_ili9341.h"
#elif CONFIG_EXAMPLE_LCD_CONTROLLER_GC9A01
#include "esp_lcd_gc9a01.h"
#endif

#if CONFIG_EXAMPLE_LCD_TOUCH_CONTROLLER_STMPE610
#include "esp_lcd_touch_stmpe610.h"
#endif

static const char *TAG = "example";

// Using SPI2 in the example
#define LCD_HOST  SPI2_HOST

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//////////////////// Please update the following configuration according to your LCD spec //////////////////////////////
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#define EXAMPLE_LCD_PIXEL_CLOCK_HZ     (20 * 1000 * 1000)
#define EXAMPLE_LCD_BK_LIGHT_ON_LEVEL  1
#define EXAMPLE_LCD_BK_LIGHT_OFF_LEVEL !EXAMPLE_LCD_BK_LIGHT_ON_LEVEL
#define EXAMPLE_PIN_NUM_SCLK           10
#define EXAMPLE_PIN_NUM_MOSI           11
#define EXAMPLE_PIN_NUM_MISO           12
#define EXAMPLE_PIN_NUM_LCD_DC         8
#define EXAMPLE_PIN_NUM_LCD_RST        14
#define EXAMPLE_PIN_NUM_LCD_CS         9
#define EXAMPLE_PIN_NUM_BK_LIGHT       2
#define EXAMPLE_PIN_NUM_TOUCH_CS       15

// The pixel number in horizontal and vertical
#if CONFIG_EXAMPLE_LCD_CONTROLLER_ILI9341
#define EXAMPLE_LCD_H_RES              240
#define EXAMPLE_LCD_V_RES              320
#elif CONFIG_EXAMPLE_LCD_CONTROLLER_GC9A01
#define EXAMPLE_LCD_H_RES              240
#define EXAMPLE_LCD_V_RES              240
#endif
// Bit number used to represent command and parameter
#define EXAMPLE_LCD_CMD_BITS           8
#define EXAMPLE_LCD_PARAM_BITS         8

#define EXAMPLE_LVGL_TICK_PERIOD_MS    2
#define EXAMPLE_LVGL_TASK_MAX_DELAY_MS 40
#define EXAMPLE_LVGL_TASK_MIN_DELAY_MS 1
#define EXAMPLE_LVGL_TASK_STACK_SIZE   (4 * 1024)
#define EXAMPLE_LVGL_TASK_PRIORITY     2

#define EXAMPLE_IMU_TASK_DELAY_MS      50
#define EXAMPLE_IMU_TASK_MIN_DELAY_MS  1
#define EXAMPLE_IMU_TASK_STACK_SIZE    (4 * 1024)
#define EXAMPLE_IMU_TASK_PRIORITY      3

static QueueHandle_t imu_data_queue = NULL;
static SemaphoreHandle_t lvgl_mux = NULL;
static SemaphoreHandle_t i2c_mux = NULL;

#if CONFIG_EXAMPLE_LCD_TOUCH_ENABLED
esp_lcd_touch_handle_t tp = NULL;
#endif

typedef struct {
    int16_t dat_x;
    int16_t dat_y;
    int16_t dat_z;
} imu_data_t;

typedef struct {
    uint16_t    timestamp[2];
    int16_t     temperature;
    imu_data_t  accelerometer;
    imu_data_t  gyro;
} imu_msg_t;

extern void set_accel_values(int16_t xval, int16_t yval, int16_t zval);
extern void set_gyro_values(int16_t xval, int16_t yval, int16_t zval);
extern void set_temp_value(int16_t temp_val, uint16_t ts_low_val, uint16_t ts_high_val);
extern void demo_ui(lv_disp_t *disp);

static bool example_notify_lvgl_flush_ready(esp_lcd_panel_io_handle_t panel_io, esp_lcd_panel_io_event_data_t *edata, void *user_ctx)
{
    lv_disp_drv_t *disp_driver = (lv_disp_drv_t *)user_ctx;
    lv_disp_flush_ready(disp_driver);
    return false;
}

static void example_lvgl_flush_cb(lv_disp_drv_t *drv, const lv_area_t *area, lv_color_t *color_map)
{
    esp_lcd_panel_handle_t panel_handle = (esp_lcd_panel_handle_t) drv->user_data;
    int offsetx1 = area->x1;
    int offsetx2 = area->x2;
    int offsety1 = area->y1;
    int offsety2 = area->y2;
    // copy a buffer's content to a specific area of the display
    esp_lcd_panel_draw_bitmap(panel_handle, offsetx1, offsety1, offsetx2 + 1, offsety2 + 1, color_map);
}

/* Rotate display and touch, when rotated screen in LVGL. Called when driver parameters are updated. */
static void example_lvgl_port_update_callback(lv_disp_drv_t *drv)
{
    esp_lcd_panel_handle_t panel_handle = (esp_lcd_panel_handle_t) drv->user_data;

    switch (drv->rotated) {
    case LV_DISP_ROT_NONE:
        // Rotate LCD display
        esp_lcd_panel_swap_xy(panel_handle, false);
        esp_lcd_panel_mirror(panel_handle, true, false);
#if CONFIG_EXAMPLE_LCD_TOUCH_ENABLED
        // Rotate LCD touch
        esp_lcd_touch_set_mirror_y(tp, false);
        esp_lcd_touch_set_mirror_x(tp, false);
#endif
        break;
    case LV_DISP_ROT_90:
        // Rotate LCD display
        esp_lcd_panel_swap_xy(panel_handle, true);
        esp_lcd_panel_mirror(panel_handle, true, true);
#if CONFIG_EXAMPLE_LCD_TOUCH_ENABLED
        // Rotate LCD touch
        esp_lcd_touch_set_mirror_y(tp, false);
        esp_lcd_touch_set_mirror_x(tp, false);
#endif
        break;
    case LV_DISP_ROT_180:
        // Rotate LCD display
        esp_lcd_panel_swap_xy(panel_handle, false);
        esp_lcd_panel_mirror(panel_handle, false, true);
#if CONFIG_EXAMPLE_LCD_TOUCH_ENABLED
        // Rotate LCD touch
        esp_lcd_touch_set_mirror_y(tp, false);
        esp_lcd_touch_set_mirror_x(tp, false);
#endif
        break;
    case LV_DISP_ROT_270:
        // Rotate LCD display
        esp_lcd_panel_swap_xy(panel_handle, true);
        esp_lcd_panel_mirror(panel_handle, false, false);
#if CONFIG_EXAMPLE_LCD_TOUCH_ENABLED
        // Rotate LCD touch
        esp_lcd_touch_set_mirror_y(tp, false);
        esp_lcd_touch_set_mirror_x(tp, false);
#endif
        break;
    }
}

#if CONFIG_EXAMPLE_LCD_TOUCH_ENABLED
static void example_lvgl_touch_cb(lv_indev_drv_t * drv, lv_indev_data_t * data)
{
    uint16_t touchpad_x[1] = {0};
    uint16_t touchpad_y[1] = {0};
    uint8_t touchpad_cnt = 0;

    /* Read touch controller data */
    esp_lcd_touch_read_data(drv->user_data);

    /* Get coordinates */
    bool touchpad_pressed = esp_lcd_touch_get_coordinates(drv->user_data, touchpad_x, touchpad_y, NULL, &touchpad_cnt, 1);

    if (touchpad_pressed && touchpad_cnt > 0) {
        data->point.x = touchpad_x[0];
        data->point.y = touchpad_y[0];
        data->state = LV_INDEV_STATE_PRESSED;
    } else {
        data->state = LV_INDEV_STATE_RELEASED;
    }
}
#endif

static void example_increase_lvgl_tick(void *arg)
{
    /* Tell LVGL how many milliseconds has elapsed */
    lv_tick_inc(EXAMPLE_LVGL_TICK_PERIOD_MS);
}

bool example_lvgl_lock(int timeout_ms)
{
    // Convert timeout in milliseconds to FreeRTOS ticks
    // If `timeout_ms` is set to -1, the program will block until the condition is met
    const TickType_t timeout_ticks = (timeout_ms == -1) ? portMAX_DELAY : pdMS_TO_TICKS(timeout_ms);
    return xSemaphoreTakeRecursive(lvgl_mux, timeout_ticks) == pdTRUE;
}

void example_lvgl_unlock(void)
{
    xSemaphoreGiveRecursive(lvgl_mux);
}

bool example_i2c_lock(int timeout_ms)
{
    // Convert timeout in milliseconds to FreeRTOS ticks
    // If `timeout_ms` is set to -1, the program will block until the condition is met
    const TickType_t timeout_ticks = (timeout_ms == -1) ? portMAX_DELAY : pdMS_TO_TICKS(timeout_ms);
    return xSemaphoreTakeRecursive(i2c_mux, timeout_ticks) == pdTRUE;
}

void example_i2c_unlock(void)
{
    xSemaphoreGiveRecursive(i2c_mux);
}

static void example_lvgl_port_task(void *arg)
{
    imu_msg_t imu_data;
    ESP_LOGI(TAG, "Starting LVGL task");
    uint32_t task_delay_ms = EXAMPLE_LVGL_TASK_MAX_DELAY_MS;
    while (1) {
        bool data_ready = false;
        if (xQueueReceive(imu_data_queue, &imu_data, (TickType_t)0) == pdPASS) {
            data_ready = true;
        }
        // Lock the mutex due to the LVGL APIs are not thread-safe
        if (example_lvgl_lock(-1)) {
            if (data_ready) {
                set_accel_values(imu_data.accelerometer.dat_x, imu_data.accelerometer.dat_y, imu_data.accelerometer.dat_z);
                set_gyro_values(imu_data.gyro.dat_x, imu_data.gyro.dat_y, imu_data.gyro.dat_z);
                set_temp_value(imu_data.temperature, imu_data.timestamp[0], imu_data.timestamp[1]);
            }
            task_delay_ms = lv_timer_handler();
            // Release the mutex
            example_lvgl_unlock();
        }
        if (task_delay_ms > EXAMPLE_LVGL_TASK_MAX_DELAY_MS) {
            task_delay_ms = EXAMPLE_LVGL_TASK_MAX_DELAY_MS;
        } else if (task_delay_ms < EXAMPLE_LVGL_TASK_MIN_DELAY_MS) {
            task_delay_ms = EXAMPLE_LVGL_TASK_MIN_DELAY_MS;
        }
        vTaskDelay(pdMS_TO_TICKS(task_delay_ms));
    }
}

static void example_imu_port_task(void *arg)
{
    ESP_LOGI(TAG, "Starting IMU task");
    i2c_master_bus_handle_t i2c_bus_handle = (i2c_master_bus_handle_t) arg;

    ESP_LOGI(TAG, "Adding IMU device to I2C bus");
    i2c_master_dev_handle_t imu_device_handle;
    i2c_device_config_t imu_device_config = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = 0x6B,
        .scl_speed_hz = 400000,
    };
    ESP_ERROR_CHECK(i2c_master_bus_add_device(i2c_bus_handle, &imu_device_config, &imu_device_handle));

    uint8_t cmd_buffer[16];
    uint8_t buffer[32];
    memset(cmd_buffer, 0, sizeof(cmd_buffer));

    if (example_i2c_lock(-1)) {
        ESP_LOGI(TAG, "Probing IMU address");
        esp_err_t resp_code = i2c_master_probe(i2c_bus_handle, imu_device_config.device_address, 100);
        ESP_LOGI(TAG, "Probe returned: %d", resp_code);
        // Read CTRL1
        cmd_buffer[0] = 0x02;
        resp_code = i2c_master_transmit_receive(imu_device_handle, cmd_buffer, 1, buffer, 1, 200);
        ESP_LOGI(TAG, "I2C txn returned: %d", resp_code);
        ESP_LOGI(TAG, "CTRL1: 0x%X", buffer[0]);
        // Set the Address Auto-Increment bit and write CTRL1
        cmd_buffer[0] = 0x02;
        cmd_buffer[1] = buffer[0] | 0x40; // Enable auto-increment
        resp_code = i2c_master_transmit(imu_device_handle, cmd_buffer, 2, 100);
        ESP_LOGI(TAG, "CTRL1 result: %d", resp_code);
        cmd_buffer[0] = 0x03;
        cmd_buffer[1] = 0x05; // Accelerometer +/-2g and 250 Hz ODR
        cmd_buffer[2] = 0x45; // Gyroscope +/-256dps and 250 Hz ODR
        cmd_buffer[3] = 0x02; // Magnetometer 250 Hz ODR
        resp_code = i2c_master_transmit(imu_device_handle, cmd_buffer, 4, 100);
        ESP_LOGI(TAG, "CTRL2/3/4 result: %d", resp_code);
        cmd_buffer[0] = 0x08;
        cmd_buffer[1] = 0x07; // Enable accelerometer, gyroscope, & magnetometer
        resp_code = i2c_master_transmit(imu_device_handle, cmd_buffer, 2, 100);
        ESP_LOGI(TAG, "CTRL7 result: %d", resp_code);
        cmd_buffer[0] = 0x00;
        resp_code = i2c_master_transmit_receive(imu_device_handle, cmd_buffer, 1, buffer, 2, 200);
        if (resp_code == ESP_OK) {
            ESP_LOGI(TAG, "IMU ID: 0x%X  Rev: 0x%X", buffer[0], buffer[1]);
        } else {
            ESP_LOGW(TAG, "Failed to read data from IMU");
        }
        example_i2c_unlock();
    } else {
        ESP_LOGW(TAG, "Failed to lock I2C bus");
    }

    uint32_t task_delay_ms = EXAMPLE_IMU_TASK_DELAY_MS;
    while (1) {
        imu_msg_t imu_data;
        // Lock the mutex due to the LVGL APIs are not thread-safe
        if (example_i2c_lock(-1)) {
            cmd_buffer[0] = 0x30;
            esp_err_t resp_code = i2c_master_transmit_receive(imu_device_handle, cmd_buffer, 1, buffer, 17, 50);
            if (resp_code == ESP_OK) {
                imu_data.timestamp[0] = buffer[0] | buffer[1] << 8;
                imu_data.timestamp[1] = buffer[2];
                imu_data.temperature = buffer[3] >> 7 | buffer[4] << 1;
                imu_data.accelerometer.dat_x = buffer[5] | buffer[6] << 8;
                imu_data.accelerometer.dat_x += (imu_data.accelerometer.dat_x > 0) ? 819 : -819;
                imu_data.accelerometer.dat_x /= 1638;
                imu_data.accelerometer.dat_y = buffer[7] | buffer[8] << 8;
                imu_data.accelerometer.dat_y += (imu_data.accelerometer.dat_y > 0) ? 819 : -819;
                imu_data.accelerometer.dat_y /= 1638;
                imu_data.accelerometer.dat_z = buffer[9] | buffer[10] << 8;
                imu_data.accelerometer.dat_z += (imu_data.accelerometer.dat_z > 0) ? 819 : -819;
                imu_data.accelerometer.dat_z /= 1638;
                imu_data.gyro.dat_x = buffer[11] | buffer[12] << 8;
                imu_data.gyro.dat_x /= 128;
                imu_data.gyro.dat_y = buffer[13] | buffer[14] << 8;
                imu_data.gyro.dat_y /= 128;
                imu_data.gyro.dat_z = buffer[15] | buffer[16] << 8;
                imu_data.gyro.dat_z /= 128;
                xQueueSend(imu_data_queue, &imu_data, 0);
            } else {
                ESP_LOGW(TAG, "Failed to read data from IMU");
            }
            // Release the mutex
            example_i2c_unlock();
        }
        vTaskDelay(pdMS_TO_TICKS(task_delay_ms));
    }
}

void app_main(void)
{
    static lv_disp_draw_buf_t disp_buf; // contains internal graphic buffer(s) called draw buffer(s)
    static lv_disp_drv_t disp_drv;      // contains callback functions

    ESP_LOGI(TAG, "Turn off LCD backlight");
    gpio_config_t bk_gpio_config = {
        .mode = GPIO_MODE_OUTPUT,
        .pin_bit_mask = 1ULL << EXAMPLE_PIN_NUM_BK_LIGHT
    };
    ESP_ERROR_CHECK(gpio_config(&bk_gpio_config));

    ESP_LOGI(TAG, "Initialize SPI bus");
    spi_bus_config_t buscfg = {
        .sclk_io_num = EXAMPLE_PIN_NUM_SCLK,
        .mosi_io_num = EXAMPLE_PIN_NUM_MOSI,
        .miso_io_num = EXAMPLE_PIN_NUM_MISO,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = EXAMPLE_LCD_H_RES * 80 * sizeof(uint16_t),
    };
    ESP_ERROR_CHECK(spi_bus_initialize(LCD_HOST, &buscfg, SPI_DMA_CH_AUTO));

    ESP_LOGI(TAG, "Install panel IO");
    esp_lcd_panel_io_handle_t io_handle = NULL;
    esp_lcd_panel_io_spi_config_t io_config = {
        .dc_gpio_num = EXAMPLE_PIN_NUM_LCD_DC,
        .cs_gpio_num = EXAMPLE_PIN_NUM_LCD_CS,
        .pclk_hz = EXAMPLE_LCD_PIXEL_CLOCK_HZ,
        .lcd_cmd_bits = EXAMPLE_LCD_CMD_BITS,
        .lcd_param_bits = EXAMPLE_LCD_PARAM_BITS,
        .spi_mode = 0,
        .trans_queue_depth = 10,
        .on_color_trans_done = example_notify_lvgl_flush_ready,
        .user_ctx = &disp_drv,
    };
    // Attach the LCD to the SPI bus
    ESP_ERROR_CHECK(esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)LCD_HOST, &io_config, &io_handle));

    esp_lcd_panel_handle_t panel_handle = NULL;
    esp_lcd_panel_dev_config_t panel_config = {
        .reset_gpio_num = EXAMPLE_PIN_NUM_LCD_RST,
        .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_BGR,
        .bits_per_pixel = 16,
    };
#if CONFIG_EXAMPLE_LCD_CONTROLLER_ILI9341
    ESP_LOGI(TAG, "Install ILI9341 panel driver");
    ESP_ERROR_CHECK(esp_lcd_new_panel_ili9341(io_handle, &panel_config, &panel_handle));
#elif CONFIG_EXAMPLE_LCD_CONTROLLER_GC9A01
    ESP_LOGI(TAG, "Install GC9A01 panel driver");
    ESP_ERROR_CHECK(esp_lcd_new_panel_gc9a01(io_handle, &panel_config, &panel_handle));
#endif

    ESP_ERROR_CHECK(esp_lcd_panel_reset(panel_handle));
    ESP_ERROR_CHECK(esp_lcd_panel_init(panel_handle));
#if CONFIG_EXAMPLE_LCD_CONTROLLER_GC9A01
    ESP_ERROR_CHECK(esp_lcd_panel_invert_color(panel_handle, true));
#endif
    ESP_ERROR_CHECK(esp_lcd_panel_mirror(panel_handle, true, false));

    // user can flush pre-defined pattern to the screen before we turn on the screen or backlight
    ESP_ERROR_CHECK(esp_lcd_panel_disp_on_off(panel_handle, true));

#if CONFIG_EXAMPLE_LCD_TOUCH_ENABLED
    esp_lcd_panel_io_handle_t tp_io_handle = NULL;
    esp_lcd_panel_io_spi_config_t tp_io_config = ESP_LCD_TOUCH_IO_SPI_STMPE610_CONFIG(EXAMPLE_PIN_NUM_TOUCH_CS);
    // Attach the TOUCH to the SPI bus
    ESP_ERROR_CHECK(esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)LCD_HOST, &tp_io_config, &tp_io_handle));

    esp_lcd_touch_config_t tp_cfg = {
        .x_max = EXAMPLE_LCD_H_RES,
        .y_max = EXAMPLE_LCD_V_RES,
        .rst_gpio_num = -1,
        .int_gpio_num = -1,
        .flags = {
            .swap_xy = 0,
            .mirror_x = 0,
            .mirror_y = 0,
        },
    };

#if CONFIG_EXAMPLE_LCD_TOUCH_CONTROLLER_STMPE610
    ESP_LOGI(TAG, "Initialize touch controller STMPE610");
    ESP_ERROR_CHECK(esp_lcd_touch_new_spi_stmpe610(tp_io_handle, &tp_cfg, &tp));
#endif // CONFIG_EXAMPLE_LCD_TOUCH_CONTROLLER_STMPE610
#endif // CONFIG_EXAMPLE_LCD_TOUCH_ENABLED

    ESP_LOGI(TAG, "Turn on LCD backlight");
    gpio_set_level(EXAMPLE_PIN_NUM_BK_LIGHT, EXAMPLE_LCD_BK_LIGHT_ON_LEVEL);

    ESP_LOGI(TAG, "Initialize LVGL library");
    lv_init();
    // alloc draw buffers used by LVGL
    // it's recommended to choose the size of the draw buffer(s) to be at least 1/10 screen sized
    lv_color_t *buf1 = heap_caps_malloc(EXAMPLE_LCD_H_RES * 20 * sizeof(lv_color_t), MALLOC_CAP_DMA);
    assert(buf1);
    lv_color_t *buf2 = heap_caps_malloc(EXAMPLE_LCD_H_RES * 20 * sizeof(lv_color_t), MALLOC_CAP_DMA);
    assert(buf2);
    // initialize LVGL draw buffers
    lv_disp_draw_buf_init(&disp_buf, buf1, buf2, EXAMPLE_LCD_H_RES * 20);

    ESP_LOGI(TAG, "Register display driver to LVGL");
    lv_disp_drv_init(&disp_drv);
    disp_drv.hor_res = EXAMPLE_LCD_H_RES;
    disp_drv.ver_res = EXAMPLE_LCD_V_RES;
    disp_drv.flush_cb = example_lvgl_flush_cb;
    disp_drv.drv_update_cb = example_lvgl_port_update_callback;
    disp_drv.draw_buf = &disp_buf;
    disp_drv.user_data = panel_handle;
    lv_disp_t *disp = lv_disp_drv_register(&disp_drv);

    ESP_LOGI(TAG, "Install LVGL tick timer");
    // Tick interface for LVGL (using esp_timer to generate 2ms periodic event)
    const esp_timer_create_args_t lvgl_tick_timer_args = {
        .callback = &example_increase_lvgl_tick,
        .name = "lvgl_tick"
    };
    esp_timer_handle_t lvgl_tick_timer = NULL;
    ESP_ERROR_CHECK(esp_timer_create(&lvgl_tick_timer_args, &lvgl_tick_timer));
    ESP_ERROR_CHECK(esp_timer_start_periodic(lvgl_tick_timer, EXAMPLE_LVGL_TICK_PERIOD_MS * 1000));

#if CONFIG_EXAMPLE_LCD_TOUCH_ENABLED
    static lv_indev_drv_t indev_drv;    // Input device driver (Touch)
    lv_indev_drv_init(&indev_drv);
    indev_drv.type = LV_INDEV_TYPE_POINTER;
    indev_drv.disp = disp;
    indev_drv.read_cb = example_lvgl_touch_cb;
    indev_drv.user_data = tp;

    lv_indev_drv_register(&indev_drv);
#endif

    // Enable the I2C bus
    i2c_master_bus_handle_t i2c_bus_handle;
    i2c_master_bus_config_t i2c_master_config = {
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .i2c_port = I2C_NUM_0,
        .scl_io_num = GPIO_NUM_7,
        .sda_io_num = GPIO_NUM_6,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };
    ESP_ERROR_CHECK(i2c_new_master_bus(&i2c_master_config, &i2c_bus_handle));

    imu_data_queue = xQueueCreate(10, sizeof(imu_msg_t));
    assert(imu_data_queue);
    i2c_mux = xSemaphoreCreateRecursiveMutex();
    assert(i2c_mux);
    lvgl_mux = xSemaphoreCreateRecursiveMutex();
    assert(lvgl_mux);

    ESP_LOGI(TAG, "Create LVGL task");
    xTaskCreate(example_lvgl_port_task, "LVGL", EXAMPLE_LVGL_TASK_STACK_SIZE, NULL, EXAMPLE_LVGL_TASK_PRIORITY, NULL);

    ESP_LOGI(TAG, "Display LVGL Meter Widget");
    // Lock the mutex due to the LVGL APIs are not thread-safe
    if (example_lvgl_lock(-1)) {
        demo_ui(disp);
        // Release the mutex
        example_lvgl_unlock();
    }

    ESP_LOGI(TAG, "Create IMU task");
    xTaskCreate(example_imu_port_task, "IMU", EXAMPLE_IMU_TASK_STACK_SIZE, (void * const) i2c_bus_handle, EXAMPLE_IMU_TASK_PRIORITY, NULL);
}
