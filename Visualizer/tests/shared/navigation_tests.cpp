#include <scanner/navigation.h>
#include <scanner/sensors.h>

#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <numbers>

namespace
{
    using Vec = std::array<float, 3>;

    constexpr float Degree = std::numbers::pi_v<float> / 180.0f;
    constexpr float Dt = 0.005f; // 200 Hz, as on the device

    // Earth's field in the world frame (x north, y west, z up).
    constexpr Vec Field { 0.20f, 0.0f, -0.45f };

    // What a device rotated by `yaw` about z (level) measures.
    Vec bodyField(float yaw)
    {
        const float c = std::cos(yaw);
        const float s = std::sin(yaw);
        return { c * Field[0] + s * Field[1], -s * Field[0] + c * Field[1], Field[2] };
    }

    scanner_nav makeNav()
    {
        scanner_nav_config config {};
        scanner_nav_default_config(&config);
        scanner_nav nav {};
        scanner_nav_init(&nav, &config);
        return nav;
    }

    void runStill(scanner_nav& nav, float seconds, const Vec& mag, const Vec& gyro = {})
    {
        const Vec accel { 0.0f, 0.0f, SCANNER_GRAVITY };
        const int steps = static_cast<int>(seconds / Dt);
        for (int i = 0; i < steps; ++i)
            scanner_nav_update(&nav, accel.data(), gyro.data(), mag.data(), Dt);
    }

    Vec euler(const scanner_nav& nav)
    {
        Vec out {};
        scanner_quat_to_euler(nav.ahrs.q, out.data());
        return out;
    }
} // namespace

TEST(Quaternion, RotatesAndUnrotates)
{
    const float half = 45.0f * Degree; // 90 degrees about z
    const std::array q { std::cos(half), 0.0f, 0.0f, std::sin(half) };
    const Vec x { 1.0f, 0.0f, 0.0f };
    Vec world {};
    scanner_quat_rotate(q.data(), x.data(), world.data());
    EXPECT_NEAR(world[0], 0.0f, 1e-6f);
    EXPECT_NEAR(world[1], 1.0f, 1e-6f);

    Vec back {};
    scanner_quat_rotate_inverse(q.data(), world.data(), back.data());
    EXPECT_NEAR(back[0], 1.0f, 1e-6f);
    EXPECT_NEAR(back[1], 0.0f, 1e-6f);

    Vec angles {};
    scanner_quat_to_euler(q.data(), angles.data());
    EXPECT_NEAR(angles[2], 90.0f * Degree, 1e-5f);
}

TEST(Quaternion, InitialOrientationFromGravityAndField)
{
    for (const float yaw : { 0.0f, 60.0f, -135.0f }) {
        const Vec accel { 0.0f, 0.0f, SCANNER_GRAVITY };
        const Vec mag = bodyField(yaw * Degree);
        std::array<float, 4> q {};
        ASSERT_TRUE(scanner_quat_from_accel_mag(accel.data(), mag.data(), q.data()));
        Vec angles {};
        scanner_quat_to_euler(q.data(), angles.data());
        EXPECT_NEAR(angles[0], 0.0f, 1e-4f);
        EXPECT_NEAR(angles[1], 0.0f, 1e-4f);
        EXPECT_NEAR(angles[2], yaw * Degree, 1e-4f) << yaw;
    }

    // Tilted 30 degrees about x (right side down): roll follows.
    const float roll = 30.0f * Degree;
    const Vec tilted { 0.0f, SCANNER_GRAVITY * std::sin(roll), SCANNER_GRAVITY * std::cos(roll) };
    std::array<float, 4> q {};
    ASSERT_TRUE(scanner_quat_from_accel_mag(tilted.data(), nullptr, q.data()));
    Vec angles {};
    scanner_quat_to_euler(q.data(), angles.data());
    EXPECT_NEAR(angles[0], roll, 1e-4f);

    const Vec zero {};
    EXPECT_FALSE(scanner_quat_from_accel_mag(zero.data(), nullptr, q.data()));
}

TEST(Navigation, FindsTheHeadingWhileStill)
{
    for (const float yaw : { 0.0f, 90.0f, -150.0f }) {
        scanner_nav nav = makeNav();
        runStill(nav, 3.0f, bodyField(yaw * Degree));
        const Vec angles = euler(nav);
        EXPECT_NEAR(angles[0], 0.0f, 1.0f * Degree);
        EXPECT_NEAR(angles[1], 0.0f, 1.0f * Degree);
        EXPECT_NEAR(std::remainder(angles[2] - yaw * Degree, 2.0f * std::numbers::pi_v<float>),
                    0.0f, 2.0f * Degree)
            << yaw;
        EXPECT_TRUE(nav.stationary);
    }
}

TEST(Navigation, FollowsARotation)
{
    scanner_nav nav = makeNav();
    runStill(nav, 2.0f, bodyField(0.0f));

    // Turn 90 degrees about z in 1 s, with a consistent field.
    const float rate = 90.0f * Degree;
    const Vec accel { 0.0f, 0.0f, SCANNER_GRAVITY };
    const Vec gyro { 0.0f, 0.0f, rate };
    float yaw = 0.0f;
    for (int i = 0; i < 200; ++i) {
        yaw += rate * Dt;
        const Vec mag = bodyField(yaw);
        scanner_nav_update(&nav, accel.data(), gyro.data(), mag.data(), Dt);
    }
    EXPECT_NEAR(euler(nav)[2], 90.0f * Degree, 2.0f * Degree);
}

TEST(Navigation, StillDeviceStaysPut)
{
    scanner_nav nav = makeNav();
    // A small accelerometer error that integration alone would turn into metres.
    const Vec accel { 0.05f, -0.04f, SCANNER_GRAVITY + 0.03f };
    const Vec gyro {};
    const Vec mag = bodyField(0.0f);
    for (int i = 0; i < 2000; ++i) // 10 s
        scanner_nav_update(&nav, accel.data(), gyro.data(), mag.data(), Dt);

    for (int i = 0; i < 3; ++i) {
        EXPECT_NEAR(nav.velocity[i], 0.0f, 1e-3f) << i;
        EXPECT_NEAR(nav.position[i], 0.0f, 0.02f) << i;
    }
    EXPECT_TRUE(nav.stationary);
}

TEST(Navigation, IntegratesAMove)
{
    scanner_nav nav = makeNav();
    runStill(nav, 2.0f, bodyField(0.0f));
    scanner_nav_reset_pose(&nav);

    // 1 m north: accelerate at 1 m/s^2 for 1 s, brake for 1 s.
    const Vec gyro {};
    const Vec mag = bodyField(0.0f);
    for (int i = 0; i < 400; ++i) {
        const float a = i < 200 ? 1.0f : -1.0f;
        const Vec accel { a, 0.0f, SCANNER_GRAVITY };
        scanner_nav_update(&nav, accel.data(), gyro.data(), mag.data(), Dt);
    }
    runStill(nav, 1.0f, mag);

    EXPECT_NEAR(nav.position[0], 1.0f, 0.15f); // damping costs a little
    EXPECT_NEAR(nav.position[1], 0.0f, 0.02f);
    EXPECT_NEAR(nav.position[2], 0.0f, 0.02f);
    EXPECT_NEAR(nav.velocity[0], 0.0f, 1e-3f);
}

TEST(Navigation, BarometerSetsTheHeight)
{
    scanner_nav nav = makeNav();
    const Vec mag = bodyField(0.0f);
    const float ground = 101325.0f;
    const float oneMetreUp = 101325.0f - 12.0f;

    runStill(nav, 2.0f, mag);
    for (unsigned i = 0; i < SCANNER_BARO_REFERENCE_SAMPLES; ++i) {
        EXPECT_FALSE(nav.baro_reference_set);
        scanner_nav_update_baro(&nav, ground + (i % 2 == 0 ? 2.0f : -2.0f)); // noisy
    }
    ASSERT_TRUE(nav.baro_reference_set);
    EXPECT_NEAR(nav.baro_reference, ground, 0.1f);

    // 10 s at 1 m higher; baro at 50 Hz.
    const Vec accel { 0.0f, 0.0f, SCANNER_GRAVITY };
    const Vec gyro {};
    for (int i = 0; i < 2000; ++i) {
        scanner_nav_update(&nav, accel.data(), gyro.data(), mag.data(), Dt);
        if (i % 4 == 0)
            scanner_nav_update_baro(&nav, oneMetreUp);
    }
    EXPECT_NEAR(nav.baro_altitude, 1.0f, 0.05f);
    EXPECT_NEAR(nav.position[2], 1.0f, 0.1f);

    // A reset re-takes the reference here.
    scanner_nav_reset_pose(&nav);
    for (int i = 0; i < 400; ++i) {
        scanner_nav_update(&nav, accel.data(), gyro.data(), mag.data(), Dt);
        if (i % 4 == 0)
            scanner_nav_update_baro(&nav, oneMetreUp);
    }
    EXPECT_NEAR(nav.baro_altitude, 0.0f, 1e-3f);
    EXPECT_NEAR(nav.position[2], 0.0f, 1e-3f);
}

TEST(Navigation, CalibratesTheGyroBias)
{
    scanner_nav nav = makeNav();
    const Vec mag = bodyField(0.0f);
    const Vec bias { 0.02f, -0.01f, 0.005f };

    scanner_nav_calibrate_gyro(&nav, 400);
    EXPECT_TRUE(scanner_nav_is_calibrating(&nav));
    runStill(nav, 2.0f, mag, bias);
    EXPECT_FALSE(scanner_nav_is_calibrating(&nav));
    for (std::size_t i = 0; i < 3; ++i)
        EXPECT_NEAR(nav.gyro_bias[i], bias.at(i), 1e-5f) << i;

    // With the bias removed the heading holds.
    runStill(nav, 30.0f, mag, bias);
    EXPECT_NEAR(euler(nav)[2], 0.0f, 1.0f * Degree);
}
