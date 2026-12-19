#include "scanner/navigation.h"

#include "scanner/sensors.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

/* ---- Vectors and quaternions --------------------------------------------------- */

static float dot3(const float a[3], const float b[3])
{
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

static void cross3(const float a[3], const float b[3], float out[3])
{
    const float x = a[1] * b[2] - a[2] * b[1];
    const float y = a[2] * b[0] - a[0] * b[2];
    const float z = a[0] * b[1] - a[1] * b[0];
    out[0] = x;
    out[1] = y;
    out[2] = z;
}

static float norm3(const float v[3])
{
    return sqrtf(dot3(v, v));
}

static bool normalize3(float v[3])
{
    const float length = norm3(v);
    if (!(length > 1e-9f))
        return false;
    for (int i = 0; i < 3; ++i)
        v[i] /= length;
    return true;
}

void scanner_quat_normalize(float q[4])
{
    const float length = sqrtf(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
    if (!(length > 1e-9f)) {
        q[0] = 1.0f;
        q[1] = q[2] = q[3] = 0.0f;
        return;
    }
    for (int i = 0; i < 4; ++i)
        q[i] /= length;
}

void scanner_quat_rotate(const float q[4], const float v[3], float out[3])
{
    /* v' = v + 2w (u x v) + 2 u x (u x v), u = vector part */
    const float u[3] = { q[1], q[2], q[3] };
    float t[3];
    cross3(u, v, t);
    for (int i = 0; i < 3; ++i)
        t[i] *= 2.0f;

    float ut[3];
    cross3(u, t, ut);
    const float input[3] = { v[0], v[1], v[2] };
    for (int i = 0; i < 3; ++i)
        out[i] = input[i] + q[0] * t[i] + ut[i];
}

void scanner_quat_rotate_inverse(const float q[4], const float v[3], float out[3])
{
    const float conjugate[4] = { q[0], -q[1], -q[2], -q[3] };
    scanner_quat_rotate(conjugate, v, out);
}

/* Rows of m are the world axes expressed in the body frame (m maps body -> world). */
static void quat_from_matrix(const float m[3][3], float q[4])
{
    const float trace = m[0][0] + m[1][1] + m[2][2];
    if (trace > 0.0f) {
        const float s = sqrtf(trace + 1.0f) * 2.0f;
        q[0] = 0.25f * s;
        q[1] = (m[2][1] - m[1][2]) / s;
        q[2] = (m[0][2] - m[2][0]) / s;
        q[3] = (m[1][0] - m[0][1]) / s;
    } else if (m[0][0] > m[1][1] && m[0][0] > m[2][2]) {
        const float s = sqrtf(1.0f + m[0][0] - m[1][1] - m[2][2]) * 2.0f;
        q[0] = (m[2][1] - m[1][2]) / s;
        q[1] = 0.25f * s;
        q[2] = (m[0][1] + m[1][0]) / s;
        q[3] = (m[0][2] + m[2][0]) / s;
    } else if (m[1][1] > m[2][2]) {
        const float s = sqrtf(1.0f + m[1][1] - m[0][0] - m[2][2]) * 2.0f;
        q[0] = (m[0][2] - m[2][0]) / s;
        q[1] = (m[0][1] + m[1][0]) / s;
        q[2] = 0.25f * s;
        q[3] = (m[1][2] + m[2][1]) / s;
    } else {
        const float s = sqrtf(1.0f + m[2][2] - m[0][0] - m[1][1]) * 2.0f;
        q[0] = (m[1][0] - m[0][1]) / s;
        q[1] = (m[0][2] + m[2][0]) / s;
        q[2] = (m[1][2] + m[2][1]) / s;
        q[3] = 0.25f * s;
    }
    if (q[0] < 0.0f)
        for (int i = 0; i < 4; ++i)
            q[i] = -q[i];
    scanner_quat_normalize(q);
}

bool scanner_quat_from_accel_mag(const float accel[3], const float mag[3], float q[4])
{
    float up[3] = { accel[0], accel[1], accel[2] };
    if (!normalize3(up))
        return false;

    /* North: the magnetometer (or the body's x axis) with its vertical part removed. */
    float north[3] = { 1.0f, 0.0f, 0.0f };
    if (mag != NULL) {
        north[0] = mag[0];
        north[1] = mag[1];
        north[2] = mag[2];
    }
    float along = dot3(north, up);
    for (int i = 0; i < 3; ++i)
        north[i] -= along * up[i];
    if (!normalize3(north)) {
        /* Pointing straight up or down: use the body's y axis instead. */
        north[0] = 0.0f;
        north[1] = 1.0f;
        north[2] = 0.0f;
        along = dot3(north, up);
        for (int i = 0; i < 3; ++i)
            north[i] -= along * up[i];
        if (!normalize3(north))
            return false;
    }

    float west[3];
    cross3(up, north, west);

    const float m[3][3] = {
        { north[0], north[1], north[2] },
        { west[0], west[1], west[2] },
        { up[0], up[1], up[2] },
    };
    quat_from_matrix(m, q);
    return true;
}

void scanner_quat_to_euler(const float q[4], float euler[3])
{
    const float w = q[0], x = q[1], y = q[2], z = q[3];
    euler[0] = atan2f(2.0f * (w * x + y * z), 1.0f - 2.0f * (x * x + y * y));
    float sin_pitch = 2.0f * (w * y - z * x);
    if (sin_pitch > 1.0f)
        sin_pitch = 1.0f;
    if (sin_pitch < -1.0f)
        sin_pitch = -1.0f;
    euler[1] = asinf(sin_pitch);
    euler[2] = atan2f(2.0f * (w * z + x * y), 1.0f - 2.0f * (y * y + z * z));
}

/* ---- Madgwick ------------------------------------------------------------------------ */

void scanner_ahrs_init(scanner_ahrs* ahrs, float beta)
{
    ahrs->q[0] = 1.0f;
    ahrs->q[1] = ahrs->q[2] = ahrs->q[3] = 0.0f;
    ahrs->beta = beta;
}

static void gradient_imu(const float q[4], const float a[3], float s[4])
{
    const float q0 = q[0], q1 = q[1], q2 = q[2], q3 = q[3];
    const float ax = a[0], ay = a[1], az = a[2];
    const float _2q0 = 2.0f * q0, _2q1 = 2.0f * q1, _2q2 = 2.0f * q2, _2q3 = 2.0f * q3;
    const float _4q0 = 4.0f * q0, _4q1 = 4.0f * q1, _4q2 = 4.0f * q2;
    const float _8q1 = 8.0f * q1, _8q2 = 8.0f * q2;
    const float q0q0 = q0 * q0, q1q1 = q1 * q1, q2q2 = q2 * q2, q3q3 = q3 * q3;

    s[0] = _4q0 * q2q2 + _2q2 * ax + _4q0 * q1q1 - _2q1 * ay;
    s[1] = _4q1 * q3q3 - _2q3 * ax + 4.0f * q0q0 * q1 - _2q0 * ay - _4q1 + _8q1 * q1q1
         + _8q1 * q2q2 + _4q1 * az;
    s[2] = 4.0f * q0q0 * q2 + _2q0 * ax + _4q2 * q3q3 - _2q3 * ay - _4q2 + _8q2 * q1q1
         + _8q2 * q2q2 + _4q2 * az;
    s[3] = 4.0f * q1q1 * q3 - _2q1 * ax + 4.0f * q2q2 * q3 - _2q2 * ay;
}

static void gradient_marg(const float q[4], const float a[3], const float m[3], float s[4])
{
    const float q0 = q[0], q1 = q[1], q2 = q[2], q3 = q[3];
    const float ax = a[0], ay = a[1], az = a[2];
    const float mx = m[0], my = m[1], mz = m[2];

    const float _2q0mx = 2.0f * q0 * mx, _2q0my = 2.0f * q0 * my, _2q0mz = 2.0f * q0 * mz;
    const float _2q1mx = 2.0f * q1 * mx;
    const float _2q0 = 2.0f * q0, _2q1 = 2.0f * q1, _2q2 = 2.0f * q2, _2q3 = 2.0f * q3;
    const float _2q0q2 = 2.0f * q0 * q2, _2q2q3 = 2.0f * q2 * q3;
    const float q0q0 = q0 * q0, q0q1 = q0 * q1, q0q2 = q0 * q2, q0q3 = q0 * q3;
    const float q1q1 = q1 * q1, q1q2 = q1 * q2, q1q3 = q1 * q3;
    const float q2q2 = q2 * q2, q2q3 = q2 * q3, q3q3 = q3 * q3;

    /* Earth's field direction in the world frame, from the current estimate. */
    const float hx = mx * q0q0 - _2q0my * q3 + _2q0mz * q2 + mx * q1q1 + _2q1 * my * q2
                   + _2q1 * mz * q3 - mx * q2q2 - mx * q3q3;
    const float hy = _2q0mx * q3 + my * q0q0 - _2q0mz * q1 + _2q1mx * q2 - my * q1q1
                   + my * q2q2 + _2q2 * mz * q3 - my * q3q3;
    const float _2bx = sqrtf(hx * hx + hy * hy);
    const float _2bz = -_2q0mx * q2 + _2q0my * q1 + mz * q0q0 + _2q1mx * q3 - mz * q1q1
                     + _2q2 * my * q3 - mz * q2q2 + mz * q3q3;
    const float _4bx = 2.0f * _2bx, _4bz = 2.0f * _2bz;

    const float fa1 = 2.0f * q1q3 - _2q0q2 - ax;
    const float fa2 = 2.0f * q0q1 + _2q2q3 - ay;
    const float fa3 = 1.0f - 2.0f * q1q1 - 2.0f * q2q2 - az;
    const float fm1 = _2bx * (0.5f - q2q2 - q3q3) + _2bz * (q1q3 - q0q2) - mx;
    const float fm2 = _2bx * (q1q2 - q0q3) + _2bz * (q0q1 + q2q3) - my;
    const float fm3 = _2bx * (q0q2 + q1q3) + _2bz * (0.5f - q1q1 - q2q2) - mz;

    s[0] = -_2q2 * fa1 + _2q1 * fa2 - _2bz * q2 * fm1 + (-_2bx * q3 + _2bz * q1) * fm2
         + _2bx * q2 * fm3;
    s[1] = _2q3 * fa1 + _2q0 * fa2 - 4.0f * q1 * fa3 + _2bz * q3 * fm1
         + (_2bx * q2 + _2bz * q0) * fm2 + (_2bx * q3 - _4bz * q1) * fm3;
    s[2] = -_2q0 * fa1 + _2q3 * fa2 - 4.0f * q2 * fa3 + (-_4bx * q2 - _2bz * q0) * fm1
         + (_2bx * q1 + _2bz * q3) * fm2 + (_2bx * q0 - _4bz * q2) * fm3;
    s[3] = _2q1 * fa1 + _2q2 * fa2 + (-_4bx * q3 + _2bz * q1) * fm1
         + (-_2bx * q0 + _2bz * q2) * fm2 + _2bx * q1 * fm3;
}

void scanner_ahrs_update(scanner_ahrs* ahrs, const float gyro[3], const float accel[3],
                         const float mag[3], float dt)
{
    float* q = ahrs->q;

    /* Correction step, from the gradient at the orientation before rotating. */
    float correction[4] = { 0.0f, 0.0f, 0.0f, 0.0f };

    float a[3] = { accel[0], accel[1], accel[2] };
    if (normalize3(a)) {
        float s[4];
        float m[3] = { 0.0f, 0.0f, 0.0f };
        bool use_mag = false;
        if (mag != NULL) {
            m[0] = mag[0];
            m[1] = mag[1];
            m[2] = mag[2];
            use_mag = normalize3(m);
        }

        if (use_mag)
            gradient_marg(q, a, m, s);
        else
            gradient_imu(q, a, s);

        const float length = sqrtf(s[0] * s[0] + s[1] * s[1] + s[2] * s[2] + s[3] * s[3]);
        if (length > 1e-9f)
            for (int i = 0; i < 4; ++i)
                correction[i] = -ahrs->beta * s[i] / length * dt;
    }

    /* Gyro: rotate by the exact increment q * exp(w dt / 2). The first-order
     * update q += q * w * dt / 2 loses ~0.25 degrees over a few fast turns. */
    const float rate = sqrtf(gyro[0] * gyro[0] + gyro[1] * gyro[1] + gyro[2] * gyro[2]);
    const float half_angle = 0.5f * rate * dt;
    if (half_angle > 1e-9f) {
        const float c = cosf(half_angle);
        const float k = sinf(half_angle) / rate;
        const float r[4] = { c, gyro[0] * k, gyro[1] * k, gyro[2] * k };
        const float p[4] = { q[0], q[1], q[2], q[3] };
        q[0] = p[0] * r[0] - p[1] * r[1] - p[2] * r[2] - p[3] * r[3];
        q[1] = p[0] * r[1] + p[1] * r[0] + p[2] * r[3] - p[3] * r[2];
        q[2] = p[0] * r[2] - p[1] * r[3] + p[2] * r[0] + p[3] * r[1];
        q[3] = p[0] * r[3] + p[1] * r[2] - p[2] * r[1] + p[3] * r[0];
    }

    for (int i = 0; i < 4; ++i)
        q[i] += correction[i];
    scanner_quat_normalize(q);
}

/* ---- Navigation ----------------------------------------------------------------------- */

void scanner_nav_default_config(scanner_nav_config* config)
{
    config->beta = 0.03f;
    config->beta_moving = 0.01f;
    config->moving_correction_delay = 5.0f;
    config->beta_settling = 2.0f;
    config->settle_time = 1.5f;
    config->still_accel_tolerance = 0.15f;
    config->still_gyro_tolerance = 0.02f;
    config->still_time = 0.25f;
    config->still_tilt_timeout = 2.0f;
    config->bias_tracking = 0.05f;
    config->startup_gyro_samples = 400u; /* 2 s at 200 Hz */
    config->accel_rejection = 0.3f;
    config->rejection_timeout = 3.0f;
    config->velocity_damping = 0.05f;
    config->baro_position_gain = 1.0f;
    config->baro_velocity_gain = 0.25f;
    config->baro_smoothing = 0.2f;
}

void scanner_nav_init(scanner_nav* nav, const scanner_nav_config* config)
{
    memset(nav, 0, sizeof *nav);
    if (config != NULL)
        nav->config = *config;
    else
        scanner_nav_default_config(&nav->config);

    nav->gravity = SCANNER_GRAVITY;
    scanner_ahrs_init(&nav->ahrs, nav->config.beta_settling);
    nav->settle_remaining = nav->config.settle_time;
    if (nav->config.startup_gyro_samples > 0u)
        scanner_nav_calibrate_gyro(nav, nav->config.startup_gyro_samples);
}

static void zero3(float v[3])
{
    v[0] = v[1] = v[2] = 0.0f;
}

void scanner_nav_reset_pose(scanner_nav* nav)
{
    zero3(nav->position);
    zero3(nav->velocity);
    zero3(nav->linear_accel);
    nav->baro_valid = false;
    nav->baro_reference_set = false;
    nav->baro_reference_sum = 0.0f;
    nav->baro_reference_count = 0;
    nav->baro_altitude = 0.0f;
}

void scanner_nav_calibrate_gyro(scanner_nav* nav, uint32_t samples)
{
    nav->gyro_calibration_remaining = samples > 0u ? samples : 1u;
    nav->gyro_calibration_count = 0;
    zero3(nav->gyro_calibration_sum);
    nav->gravity_calibration_sum = 0.0f;
}

bool scanner_nav_is_calibrating(const scanner_nav* nav)
{
    return nav->gyro_calibration_remaining > 0u;
}

void scanner_nav_update_baro(scanner_nav* nav, float pressure_pa)
{
    if (!(pressure_pa > 1000.0f && pressure_pa < 120000.0f))
        return;

    if (!nav->baro_reference_set) {
        /* One reading is noisy (MS5611: ~2 Pa, ~0.17 m): average a few. */
        nav->baro_reference_sum += pressure_pa;
        if (++nav->baro_reference_count < SCANNER_BARO_REFERENCE_SAMPLES)
            return;
        nav->baro_reference = nav->baro_reference_sum / (float)nav->baro_reference_count;
        nav->baro_reference_set = true;
        nav->baro_altitude = 0.0f;
        nav->baro_valid = true;
        return;
    }

    const float altitude = scanner_pressure_altitude(pressure_pa, nav->baro_reference);
    nav->baro_altitude += nav->config.baro_smoothing * (altitude - nav->baro_altitude);
    nav->baro_valid = true;
}

static void collect_gyro_calibration(scanner_nav* nav, const float gyro[3],
                                     const float accel[3])
{
    for (int i = 0; i < 3; ++i)
        nav->gyro_calibration_sum[i] += gyro[i];
    nav->gravity_calibration_sum += norm3(accel);
    ++nav->gyro_calibration_count;

    if (--nav->gyro_calibration_remaining == 0u) {
        const float count = (float)nav->gyro_calibration_count;
        for (int i = 0; i < 3; ++i)
            nav->gyro_bias[i] = nav->gyro_calibration_sum[i] / count;
        const float gravity = nav->gravity_calibration_sum / count;
        /* A board can read gravity a few percent off; much more means it moved. */
        if (fabsf(gravity - SCANNER_GRAVITY) < 0.1f * SCANNER_GRAVITY)
            nav->gravity = gravity;
    }
}

void scanner_nav_update(scanner_nav* nav, const float accel[3], const float gyro[3],
                        const float mag[3], float dt)
{
    if (!(dt > 0.0f))
        return;
    if (dt > 0.1f) /* a gap in the samples: don't integrate across it */
        dt = 0.1f;

    const bool calibrating = scanner_nav_is_calibrating(nav);
    if (calibrating)
        collect_gyro_calibration(nav, gyro, accel);

    const float rate[3] = {
        gyro[0] - nav->gyro_bias[0],
        gyro[1] - nav->gyro_bias[1],
        gyro[2] - nav->gyro_bias[2],
    };

    /* Orientation. */
    if (!nav->orientation_initialized)
        nav->orientation_initialized = scanner_quat_from_accel_mag(accel, mag, nav->ahrs.q);

    const bool settling = nav->settle_remaining > 0.0f;

    /* Acceleration rejection: Madgwick takes the accelerometer for gravity, so
     * a sustained push would tilt the estimate towards it and cancel the very
     * acceleration we integrate. While the measured specific force, seen
     * through the current orientation, isn't vertical gravity, only the gyro
     * turns the estimate. After rejection_timeout the accelerometer is used
     * anyway, so a wrong tilt can't lock itself out. */
    float predicted[3];
    scanner_quat_rotate(nav->ahrs.q, accel, predicted);
    predicted[2] -= nav->gravity;
    nav->accel_rejected = !settling && norm3(predicted) > nav->config.accel_rejection
                       && nav->rejection_elapsed < nav->config.rejection_timeout;
    nav->rejection_elapsed = nav->accel_rejected ? nav->rejection_elapsed + dt : 0.0f;

    /* Consumer accelerometers can't tell a gentle push from a tilt: each
     * degree of tilt error leaks 0.17 m/s^2 of gravity into the position,
     * and Madgwick's step turns towards the measured force at a fixed rate
     * however small the push. So the accelerometer corrects the tilt only
     * while still, and the (bias-corrected) gyro carries it through a move.
     * Only a long move gets a weak correction, against gyro drift. */
    nav->moving_elapsed = nav->stationary ? 0.0f : nav->moving_elapsed + dt;
    if (settling || calibrating) /* calibrating: known to be still */
        nav->ahrs.beta = nav->config.beta_settling;
    else if (nav->accel_rejected)
        nav->ahrs.beta = 0.0f;
    else if (nav->stationary)
        nav->ahrs.beta = nav->config.beta;
    else if (nav->moving_elapsed > nav->config.moving_correction_delay)
        nav->ahrs.beta = nav->config.beta_moving;
    else
        nav->ahrs.beta = 0.0f;
    scanner_ahrs_update(&nav->ahrs, rate, accel, mag, dt);

    /* Acceleration in the world frame without gravity. */
    scanner_quat_rotate(nav->ahrs.q, accel, nav->linear_accel);
    nav->linear_accel[2] -= nav->gravity;

    /* Stillness, from the sensors: no rotation, the specific force has the
     * size of gravity, and it hasn't changed since the still window began
     * (a push starting changes it; a push alone barely changes its size). */
    const float tolerance = nav->config.still_accel_tolerance;
    const float change[3] = {
        accel[0] - nav->still_reference[0],
        accel[1] - nav->still_reference[1],
        accel[2] - nav->still_reference[2],
    };
    const bool steady = norm3(rate) < nav->config.still_gyro_tolerance
                     && fabsf(norm3(accel) - nav->gravity) < tolerance
                     && norm3(change) < tolerance;
    if (steady) {
        nav->still_elapsed += dt;
    } else {
        nav->still_elapsed = 0.0f;
        for (int i = 0; i < 3; ++i)
            nav->still_reference[i] = accel[i];
    }

    /* A steady push that began before the window shows as a horizontal force
     * in the world frame. That test trusts the tilt, so after a while of
     * steady sensors it is dropped: a wrong tilt must not keep the velocity
     * from ever being zeroed (and the tilt from being corrected). */
    const bool level = norm3(nav->linear_accel) < 2.0f * tolerance;
    nav->stationary = nav->still_elapsed >= nav->config.still_time
                   && (level || nav->still_elapsed >= nav->config.still_tilt_timeout);

    /* While still, whatever the gyro reads is bias: follow it slowly, to
     * track the drift with temperature. */
    if (nav->stationary && !calibrating && !settling) {
        const float k = nav->config.bias_tracking * dt;
        for (int i = 0; i < 3; ++i)
            nav->gyro_bias[i] += k * rate[i];
        nav->gravity += k * (norm3(accel) - nav->gravity);
    }

    if (settling) {
        nav->settle_remaining -= dt;
        zero3(nav->velocity);
        return;
    }

    if (calibrating || nav->stationary) {
        zero3(nav->velocity);
    } else {
        for (int i = 0; i < 3; ++i)
            nav->velocity[i] += nav->linear_accel[i] * dt;

        const float decay = 1.0f / (1.0f + nav->config.velocity_damping * dt);
        nav->velocity[0] *= decay;
        nav->velocity[1] *= decay;
        if (!nav->baro_valid)
            nav->velocity[2] *= decay;
    }

    /* Height: second-order complementary filter towards the barometer. */
    if (nav->baro_valid && !calibrating) {
        const float error = nav->baro_altitude - nav->position[2];
        nav->position[2] += nav->config.baro_position_gain * error * dt;
        if (!nav->stationary)
            nav->velocity[2] += nav->config.baro_velocity_gain * error * dt;
    }

    for (int i = 0; i < 3; ++i)
        nav->position[i] += nav->velocity[i] * dt;
}
