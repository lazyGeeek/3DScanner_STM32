/*
 * GY-86: MPU6050 (accel, gyro), HMC5883L (magnetometer), MS5611 (barometer),
 * all on I2C1. The MPU6050's auxiliary bus is put in bypass, so the HMC5883L
 * is read directly.
 *
 * Every transfer has a timeout; a sensor that stops answering is marked
 * missing and set up again later, and a stuck bus is recovered. Nothing here
 * blocks for longer than a transfer.
 */
#ifndef GY86_H
#define GY86_H

#include "stm32f4xx_hal.h"

#include <stdbool.h>
#include <stdint.h>

typedef struct gy86_imu_sample {
    int16_t accel[3]; /* AFS_SEL=1: 8192 LSB/g */
    int16_t gyro[3];  /* FS_SEL=1: 65.5 LSB/(deg/s) */
    int16_t temperature;
} gy86_imu_sample;

typedef enum gy86_baro_phase {
    GY86_BARO_IDLE,
    GY86_BARO_PRESSURE,    /* D1 conversion running */
    GY86_BARO_TEMPERATURE, /* D2 conversion running */
} gy86_baro_phase;

typedef struct gy86 {
    I2C_HandleTypeDef* i2c;

    bool imu_ok;
    bool mag_ok;
    bool baro_ok;

    uint32_t errors;     /* failed transfers */
    uint32_t recoveries; /* bus recoveries */
    uint32_t next_retry_ms;

    /* MS5611 */
    uint16_t prom[8];
    gy86_baro_phase baro_phase;
    uint32_t baro_started_ms;
    uint32_t d1; /* last raw pressure */
    uint32_t d2; /* last raw temperature */
    bool have_d2;
    uint8_t pressures_since_temperature;
} gy86;

/* Sets up whatever answers. Returns true if the MPU6050 does. */
bool gy86_init(gy86* dev, I2C_HandleTypeDef* i2c);

/* Retries missing sensors (at most once a second). */
void gy86_maintain(gy86* dev, uint32_t now_ms);

/* True when the MPU6050 has a new sample (its data-ready flag). */
bool gy86_imu_ready(gy86* dev);
bool gy86_read_imu(gy86* dev, gy86_imu_sample* sample);

/* HMC5883L counts in its own X, Y, Z order. False on error or overflow. */
bool gy86_read_mag(gy86* dev, int16_t xyz[3]);

/*
 * Advances the MS5611's conversions; call often. Returns true when a new
 * compensated pressure (Pa) and temperature (hundredths of a degree C) are
 * ready (about every 10 ms; temperature is refreshed every few readings).
 */
bool gy86_poll_baro(gy86* dev, uint32_t now_ms, int32_t* pressure_pa, int32_t* temperature_centi_c);

#endif /* GY86_H */
