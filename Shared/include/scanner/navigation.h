/*
 * Orientation and position estimate from the GY-86, shared by the firmware
 * (which runs it on the device) and the Visualizer (whose simulator runs the
 * same code).
 *
 * - Orientation: Madgwick's MARG filter (gyroscope, accelerometer, and the
 *   magnetometer when it is valid).
 * - Position: the accelerometer, rotated into the world frame with gravity
 *   removed, is integrated twice. Zero-velocity updates (ZUPT) stop the
 *   velocity whenever the device is still, and the barometer corrects height.
 *
 * Dead reckoning with a consumer IMU drifts: expect decimetres to metres of
 * horizontal error after a few seconds of motion. It is accurate only in short
 * moves between stops.
 *
 * World frame: x = magnetic north, y = west, z = up (without a magnetometer,
 * x is the initial heading). Units: m, s, rad.
 */
#ifndef SCANNER_NAVIGATION_H
#define SCANNER_NAVIGATION_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ---- Quaternion helpers (w, x, y, z) ------------------------------------------ */

/* v_world = q * v_body * conj(q) */
void scanner_quat_rotate(const float q[4], const float v[3], float out[3]);

/* Rotates world vectors into the body frame: conj(q) * v * q. */
void scanner_quat_rotate_inverse(const float q[4], const float v[3], float out[3]);

void scanner_quat_normalize(float q[4]);

/*
 * Orientation whose body frame sees `accel` (specific force, pointing up when
 * still) and `mag` (may be NULL: heading 0) as they would be measured in the
 * world frame above. Returns false if accel is zero.
 */
bool scanner_quat_from_accel_mag(const float accel[3], const float mag[3], float q[4]);

/* Roll, pitch, yaw (rad), aerospace ZYX convention. */
void scanner_quat_to_euler(const float q[4], float euler[3]);

/* ---- Madgwick AHRS --------------------------------------------------------------- */

typedef struct scanner_ahrs {
    float q[4];
    float beta; /* gradient step: higher trusts accel/mag more */
} scanner_ahrs;

void scanner_ahrs_init(scanner_ahrs* ahrs, float beta);

/* gyro in rad/s; accel and mag in any consistent units; mag may be NULL. */
void scanner_ahrs_update(scanner_ahrs* ahrs, const float gyro[3], const float accel[3],
                         const float mag[3], float dt);

/* ---- Navigation -------------------------------------------------------------------- */

typedef struct scanner_nav_config {
    float beta;                 /* Madgwick gain while still */
    float beta_moving;          /* gain after moving_correction_delay of motion */
    float moving_correction_delay; /* s of motion on the gyro alone */
    float beta_settling;        /* gain while settling after start or reset */
    float settle_time;          /* s: orientation only, no position */
    float still_accel_tolerance; /* m/s^2: | |a| - g | below this is "still" */
    float still_gyro_tolerance;  /* rad/s */
    float still_time;            /* s still before the velocity is zeroed */
    float still_tilt_timeout;    /* s: still by the sensors alone, even if the
                                    tilt estimate disagrees (it is then wrong) */
    float bias_tracking;         /* 1/s: gyro bias follows the gyro while still */
    uint32_t startup_gyro_samples; /* gyro calibration at init (0: none) */
    float accel_rejection;       /* m/s^2: above this, accel isn't trusted for tilt */
    float rejection_timeout;     /* s: then it is used anyway, to recover */
    float velocity_damping;      /* 1/s, horizontal velocity decay (0: none) */
    float baro_position_gain;    /* 1/s, complementary filter on height */
    float baro_velocity_gain;    /* 1/s^2 */
    float baro_smoothing;        /* 0..1 low-pass on baro altitude per sample */
} scanner_nav_config;

void scanner_nav_default_config(scanner_nav_config* config);

typedef struct scanner_nav {
    scanner_nav_config config;
    scanner_ahrs ahrs;

    float position[3];
    float velocity[3];
    float linear_accel[3]; /* world frame, gravity removed */

    float gyro_bias[3]; /* rad/s, subtracted from every gyro sample */
    float gravity;      /* m/s^2: |accel| as this accelerometer reads it still */
    uint32_t gyro_calibration_remaining;
    uint32_t gyro_calibration_count;
    float gyro_calibration_sum[3];
    float gravity_calibration_sum;

    float settle_remaining;
    float still_elapsed;
    float still_reference[3]; /* body-frame accel when the still window began */
    float moving_elapsed;     /* s since the device was last stationary */
    float rejection_elapsed; /* s the accelerometer has been ignored for tilt */
    bool accel_rejected;
    bool stationary;
    bool orientation_initialized;

    bool baro_valid;
    bool baro_reference_set;
    float baro_reference;      /* Pa at the last reset, averaged */
    float baro_reference_sum;
    uint32_t baro_reference_count;
    float baro_altitude;       /* m, smoothed */
} scanner_nav;

void scanner_nav_init(scanner_nav* nav, const scanner_nav_config* config);

/*
 * One IMU sample: accel in m/s^2 and gyro in rad/s, both in the body frame,
 * and the calibrated magnetometer in the same frame (any units), or NULL.
 */
void scanner_nav_update(scanner_nav* nav, const float accel[3], const float gyro[3],
                        const float mag[3], float dt);

/*
 * A new barometer reading. The first SCANNER_BARO_REFERENCE_SAMPLES after a
 * reset are averaged into the reference (zero height).
 */
#define SCANNER_BARO_REFERENCE_SAMPLES 25u
void scanner_nav_update_baro(scanner_nav* nav, float pressure_pa);

/* Zeroes position and velocity and re-takes the barometer reference. */
void scanner_nav_reset_pose(scanner_nav* nav);

/*
 * Averages the next `samples` gyro readings into the bias, and the
 * accelerometer's magnitude into the gravity it reads. The device must be
 * still. The pose is frozen meanwhile.
 */
void scanner_nav_calibrate_gyro(scanner_nav* nav, uint32_t samples);

bool scanner_nav_is_calibrating(const scanner_nav* nav);

#ifdef __cplusplus
}
#endif

#endif /* SCANNER_NAVIGATION_H */
