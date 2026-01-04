#include "inttypes.h"

typedef struct {
    unsigned sensor_disable:1;  // 1: disables internal 2 MHz oscillator, 0: enables
    unsigned reserved_1:4;      // Reserved
    unsigned big_endian:1;      // 1: SPI read data big endian, 0: little endian (What about I2C?)
    unsigned auto_increment:1;  // 1: Auto increment register addresses, 0: disables
    unsigned spi_3_wire:1;      // 1: SPI is configured as 3-wire, 0: configured as 4-wire
} general_config_t;             // CTRL1 Address: 0x02

typedef struct {
    unsigned odr:4;             // 0x00: Normal mode, 8000 Hz; each value through 0x08 halves the rate, so 0x08 sets 31.25 Hz. See datasheet for additional values for Low-Power modes.
    unsigned range:3;           // 0x00: +/- 2g; 0x01: +/- 4g; 0x02: +/- 8g; 0x03: +/- 16g
    unsigned self_test:1;       // Enable Accelerometer Self Test
} accelerometer_config_t;       // CTRL2 Address: 0x03

typedef struct {
    unsigned odr:4;             // 0x00: Normal mode, 8000 Hz; each value through 0x08 halves the rate.
    unsigned range:3;           // 0x00: +/- 16 dps; 0x01 +/- 32 dps; 0x02 +/- 64 dps; ...0x07 +/- 2048 dps
    unsigned self_test:1;       // Enable Gyroscope Self Test
} gyroscope_config_t;           // CTRL3 Address: 0x04

typedef struct {
    unsigned odr:3;             // 0x00: 1000 Hz; 0x01: 500 Hz; 0x02: 250 Hz; ...0x05: 31.25 Hz
    unsigned ext_dev:4;         // Designate external magnetometer; See datasheet
    unsigned reserved_1:1       // Reserved
} magnetometer_config_t;        // CTRL4 Address: 0x05

typedef struct {
    unsigned acc_lp_filter:1;   // Enable accelerometer low-pass filter
    unsigned acc_lp_mode:2;
    unsigned reserved_1:1;
    unsigned gyro_lp_filter:1;  // Enable gyroscope low-pass filter
    unsigned gyro_lp_mode:2;
    unsigned reserved_2:1;
} filter_config_t;              // CTRL5 Address: 0x06

typedef struct {
    unsigned acc_enable:1;      // 0x00: Accelerometer in stand-by or power-down mode; 0x01: Accelerometer enabled
    unsigned gyro_enable:1;     // 0x00: Gyroscope in stand-by or power-down mode; 0x01: Gyroscope enabled
    unsigned mag_enable:1;      // 0x00: Magnetometer in stand-by or power-down mode; 0x01: Magnetometer enabled
    unsigned att_enable:1;      // 0x00: AttitudeEngine disabled; 0x01 AttitudeEngine enabled
    unsigned gyro_snooze:1;     // 0x00: Gyroscope fully enabled; 0x01 Gyroscope snooze mode (Only Drive enabled, Sense disabled)
    unsigned reserved_1:1;      // Reserved
    unsigned sys_hs:1;          // 0x00: Clock based on ODR; 0x01 High-speed internal clock
    unsigned sys_sync_smpl:1;   // 0x00: syncSmpl disabled; 0x01: 
} enable_config_t;              // CTRL7 Address: 0x08

typedef struct {
    unsigned acc_data_avail:1;  // New Acceslerometer data available
    unsigned gyro_data_avail:1; // New Gyroscope data available
    unsigned mag_data_avail:1;  // New Magnetometer data available
    unsigned att_data_avail:1;  // New AttitudeEngine data available
    unsigned reserved_1:4;      // Reserved
} output_status_t;              // STATUS0 Address: 0x2E

typedef struct {
    uint8_t timestamp_l;        // Low order byte of 3 byte rolling timestamp
    uint8_t timestamp_m;        // Mid order byte of 3 byte rolling timestamp
    uint8_t timestamp_h;        // High order byte of 3 byte rolling timestamp
} timestamp_t;                  // TIMESTAMP Address: 0x30,0x31,0x32

typedef struct {
    uint8_t temp_l;             // Low order byte of temperature output
    uint8_t temp_h;             // High order byte of temperature output
} temp_output_t;                // TEMP_L Address: 0x33, TEMP_H Address: 0x34

typedef struct {
    uint8_t acc_x_l;            // Low order byte of accelerometer x-axis output
    uint8_t acc_x_h;            // High order byte of accelerometer x-axis output
    uint8_t acc_y_l;            // Low order byte of accelerometer y-axis output
    uint8_t acc_y_h;            // High order byte of accelerometer y-axis output
    uint8_t acc_z_l;            // Low order byte of accelerometer z-axis output
    uint8_t acc_z_h;            // High order byte of accelerometer z-axis output
} acc_output_t;

typedef struct {
    uint8_t gyro_x_l;           // Low order byte of gyroscope x-axis output
    uint8_t gyro_x_h;           // High order byte of gyroscope x-axis output
    uint8_t gyro_y_l;           // Low order byte of gyroscope y-axis output
    uint8_t gyro_y_h;           // High order byte of gyroscope y-axis output
    uint8_t gyro_z_l;           // Low order byte of gyroscope z-axis output
    uint8_t gyro_z_h;           // High order byte of gyroscope z-axis output
} gyro_output_t;

typedef struct {
    uint8_t mag_x_l;            // Low order byte of gyroscope x-axis output
    uint8_t mag_x_h;            // High order byte of gyroscope x-axis output
    uint8_t mag_y_l;            // Low order byte of gyroscope y-axis output
    uint8_t mag_y_h;            // High order byte of gyroscope y-axis output
    uint8_t mag_z_l;            // Low order byte of gyroscope z-axis output
    uint8_t mag_z_h;            // High order byte of gyroscope z-axis output
} mag_output_t;