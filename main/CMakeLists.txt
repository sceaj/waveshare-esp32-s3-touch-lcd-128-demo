idf_component_register(SRCS "demo_imu_ui.c" "demo_imu_qmi8658c.c" "spi_lcd_touch_example_main.c"
                       INCLUDE_DIRS "."
                       REQUIRES  esp_driver_i2c)
