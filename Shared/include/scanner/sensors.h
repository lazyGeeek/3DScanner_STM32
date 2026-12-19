/*
 * GY-86 sensor conversions, shared by the firmware and the Visualizer: the
 * MPU6050 accelerometer, gyroscope and thermometer, the HMC5883L magnetometer
 * and the MS5611 barometer. Pure functions, no I/O.
 */
#ifndef SCANNER_SENSORS_H
#define SCANNER_SENSORS_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define SCANNER_GRAVITY 9.80665f /* m/s^2 */
#define SCANNER_PI 3.14159265358979f

/* The full-scale ranges the firmware configures. */
#define SCANNER_ACCEL_LSB_PER_G 8192.0f  /* MPU6050 AFS_SEL=1, +-4 g */
#define SCANNER_GYRO_LSB_PER_DPS 65.5f   /* MPU6050 FS_SEL=1, +-500 dps */
#define SCANNER_MAG_LSB_PER_GAUSS 1090.0f /* HMC5883L GN=1, +-1.3 Ga */

/* The HMC5883L reports -4096 on an axis that overflowed. */
#define SCANNER_HMC5883L_OVERFLOW (-4096)

/* Raw MPU6050 counts -> m/s^2 and rad/s. */
void scanner_accel_to_si(const int16_t raw[3], float out[3]);
void scanner_gyro_to_si(const int16_t raw[3], float out[3]);

/* MPU6050 temperature register -> degrees C. */
float scanner_mpu6050_temperature(int16_t raw);

/*
 * The HMC5883L's data registers (0x03..0x08) come in the order X, Z, Y, each
 * big-endian. Unpacks them into X, Y, Z. Returns false if an axis overflowed.
 */
bool scanner_hmc5883l_unpack(const uint8_t registers[6], int16_t xyz[3]);

/*
 * Signed axis permutation: out[i] = sign[i] * in[source[i]].
 */
typedef struct scanner_axis_map {
    uint8_t source[3];
    int8_t sign[3];
} scanner_axis_map;

void scanner_axis_map_apply(const scanner_axis_map* map, const float in[3], float out[3]);

/*
 * HMC5883L axes expressed in the MPU6050's frame on a GY-86: (-X, -Y, -Z), as
 * used by flight controllers for this board (MultiWii's GY_86 orientation).
 * Boards differ: check with the procedure in the README, and change
 * SCANNER_MAG_AXIS_MAP in the firmware's app_config.h if headings run the
 * wrong way.
 */
extern const scanner_axis_map scanner_gy86_mag_to_imu;

/*
 * Magnetometer calibration: corrected = (raw - offset) * scale. offset removes
 * hard-iron distortion; scale equalizes the axes (diagonal soft-iron).
 */
typedef struct scanner_mag_correction {
    float offset[3];
    float scale[3];
} scanner_mag_correction;

void scanner_mag_correction_identity(scanner_mag_correction* correction);
void scanner_mag_correction_apply(const scanner_mag_correction* correction,
                                  const float raw[3], float out[3]);

/*
 * Computes a correction from the extremes seen while the device was turned in
 * every direction. Returns false if an axis has no range.
 */
bool scanner_mag_correction_from_extents(const float minimum[3], const float maximum[3],
                                         scanner_mag_correction* correction);

/* ---- MS5611 ------------------------------------------------------------------- */

/*
 * Checks the CRC-4 in the last PROM word (AN520). prom holds the 8 words
 * read from 0xA0..0xAE.
 */
bool scanner_ms5611_prom_valid(const uint16_t prom[8]);

/*
 * First- and second-order compensation (datasheet). d1 and d2 are the raw
 * pressure and temperature conversions. Outputs Pa and hundredths of a degree C.
 */
void scanner_ms5611_compensate(const uint16_t prom[8], uint32_t d1, uint32_t d2,
                               int32_t* pressure_pa, int32_t* temperature_centi_c);

/* Altitude in m of pressure_pa above reference_pa (international barometric formula). */
float scanner_pressure_altitude(float pressure_pa, float reference_pa);

#ifdef __cplusplus
}
#endif

#endif /* SCANNER_SENSORS_H */
