#include <scanner/sensors.h>

#include <gtest/gtest.h>

#include <array>
#include <cstdint>

TEST(Mpu6050, ScalesToSiUnits)
{
    const std::array<std::int16_t, 3> accel { 8192, -8192, 0 };
    std::array<float, 3> out {};
    scanner_accel_to_si(accel.data(), out.data());
    EXPECT_FLOAT_EQ(out[0], SCANNER_GRAVITY);
    EXPECT_FLOAT_EQ(out[1], -SCANNER_GRAVITY);
    EXPECT_FLOAT_EQ(out[2], 0.0f);

    const std::array<std::int16_t, 3> gyro { 655, 0, -655 }; // 10 dps
    scanner_gyro_to_si(gyro.data(), out.data());
    EXPECT_NEAR(out[0], 10.0f * SCANNER_PI / 180.0f, 1e-5f);
    EXPECT_NEAR(out[2], -10.0f * SCANNER_PI / 180.0f, 1e-5f);

    // Register-map formula: TEMP / 340 + 36.53.
    EXPECT_NEAR(scanner_mpu6050_temperature(0), 36.53f, 1e-4f);
    EXPECT_NEAR(scanner_mpu6050_temperature(-3400), 26.53f, 1e-4f);
}

TEST(Hmc5883l, UnpacksTheXzyRegisterOrder)
{
    // Registers 0x03..0x08: X MSB/LSB, Z MSB/LSB, Y MSB/LSB.
    const std::array<std::uint8_t, 6> registers { 0x01, 0x02, 0xFF, 0xFE, 0x00, 0x10 };
    std::array<std::int16_t, 3> xyz {};
    ASSERT_TRUE(scanner_hmc5883l_unpack(registers.data(), xyz.data()));
    EXPECT_EQ(xyz[0], 0x0102);
    EXPECT_EQ(xyz[1], 0x0010);
    EXPECT_EQ(xyz[2], -2);
}

TEST(Hmc5883l, ReportsOverflow)
{
    const std::array<std::uint8_t, 6> registers { 0x00, 0x01, 0xF0, 0x00, 0x00, 0x01 };
    std::array<std::int16_t, 3> xyz {};
    EXPECT_FALSE(scanner_hmc5883l_unpack(registers.data(), xyz.data()));
}

TEST(AxisMap, AppliesTheGy86Orientation)
{
    const std::array<float, 3> mag { 1.0f, 2.0f, 3.0f };
    std::array<float, 3> out {};
    scanner_axis_map_apply(&scanner_gy86_mag_to_imu, mag.data(), out.data());
    EXPECT_EQ(out, (std::array { -1.0f, -2.0f, -3.0f }));

    // In-place use is allowed.
    const scanner_axis_map swap { .source = { 1, 0, 2 }, .sign = { 1, -1, 1 } };
    std::array<float, 3> value { 1.0f, 2.0f, 3.0f };
    scanner_axis_map_apply(&swap, value.data(), value.data());
    EXPECT_EQ(value, (std::array { 2.0f, -1.0f, 3.0f }));
}

TEST(MagCorrection, CentersAndEqualizesTheAxes)
{
    const std::array<float, 3> minimum { -100.0f, -300.0f, 50.0f };
    const std::array<float, 3> maximum { 300.0f, 100.0f, 250.0f };
    scanner_mag_correction correction {};
    ASSERT_TRUE(scanner_mag_correction_from_extents(minimum.data(), maximum.data(), &correction));

    EXPECT_FLOAT_EQ(correction.offset[0], 100.0f);
    EXPECT_FLOAT_EQ(correction.offset[1], -100.0f);
    EXPECT_FLOAT_EQ(correction.offset[2], 150.0f);

    // Every axis's extremes map to the same +-radius.
    std::array<float, 3> low {};
    std::array<float, 3> high {};
    scanner_mag_correction_apply(&correction, minimum.data(), low.data());
    scanner_mag_correction_apply(&correction, maximum.data(), high.data());
    for (std::size_t i = 0; i < 3; ++i) {
        EXPECT_NEAR(low[i], low[0], 1e-3f) << i;
        EXPECT_NEAR(high[i], high[0], 1e-3f) << i;
        EXPECT_NEAR(high[i], -low[i], 1e-3f) << i;
    }
}

TEST(MagCorrection, RejectsAnAxisWithoutRange)
{
    const std::array<float, 3> minimum { -1.0f, 5.0f, -1.0f };
    const std::array<float, 3> maximum { 1.0f, 5.0f, 1.0f };
    scanner_mag_correction correction {};
    EXPECT_FALSE(scanner_mag_correction_from_extents(minimum.data(), maximum.data(), &correction));

    scanner_mag_correction_identity(&correction);
    const std::array<float, 3> raw { 4.0f, -5.0f, 6.0f };
    std::array<float, 3> out {};
    scanner_mag_correction_apply(&correction, raw.data(), out.data());
    EXPECT_EQ(out, raw);
}

TEST(Ms5611, MatchesTheDatasheetExample)
{
    // MS5611-01BA03 datasheet: C1..C6, D1, D2 -> TEMP 2007 (20.07 C), P 100009 (1000.09 mbar).
    const std::array<std::uint16_t, 8> prom { 0, 40127, 36924, 23317, 23282, 33464, 28312, 0 };
    std::int32_t pressure = 0;
    std::int32_t temperature = 0;
    scanner_ms5611_compensate(prom.data(), 9085466U, 8569150U, &pressure, &temperature);
    EXPECT_EQ(temperature, 2007);
    EXPECT_EQ(pressure, 100009);
}

TEST(Ms5611, AppliesSecondOrderCompensationWhenCold)
{
    // D2 for about -10 C, where the second-order terms apply.
    const std::array<std::uint16_t, 8> prom { 0, 40127, 36924, 23317, 23282, 33464, 28312, 0 };
    std::int32_t pressure = 0;
    std::int32_t temperature = 0;
    scanner_ms5611_compensate(prom.data(), 9085466U, 7680000U, &pressure, &temperature);
    // First order -9.93 C, minus T2 = dT^2 / 2^31 = 3.66 C.
    EXPECT_NEAR(temperature, -1359, 2);
    EXPECT_GT(pressure, 90000);
    EXPECT_LT(pressure, 110000);
}

TEST(Ms5611, ChecksThePromCrcFromAn520)
{
    // AN520's example PROM; its CRC-4 is 0xB.
    std::array<std::uint16_t, 8> prom { 0x3132, 0x3334, 0x3536, 0x3738,
                                        0x3940, 0x4142, 0x4344, 0x450B };
    EXPECT_TRUE(scanner_ms5611_prom_valid(prom.data()));

    prom[7] = 0x450A;
    EXPECT_FALSE(scanner_ms5611_prom_valid(prom.data()));

    prom[7] = 0x450B;
    prom[3] = 0x3638; // one bit changed
    EXPECT_FALSE(scanner_ms5611_prom_valid(prom.data()));

    // A missing sensor reads all zeros or all ones.
    const std::array<std::uint16_t, 8> zeros {};
    EXPECT_FALSE(scanner_ms5611_prom_valid(zeros.data()));
    std::array<std::uint16_t, 8> ones {};
    ones.fill(0xFFFF);
    EXPECT_FALSE(scanner_ms5611_prom_valid(ones.data()));
}

TEST(PressureAltitude, FollowsTheStandardAtmosphere)
{
    EXPECT_FLOAT_EQ(scanner_pressure_altitude(101325.0f, 101325.0f), 0.0f);
    EXPECT_NEAR(scanner_pressure_altitude(89874.6f, 101325.0f), 1000.0f, 2.0f);
    // About 12 Pa per metre near the ground.
    EXPECT_NEAR(scanner_pressure_altitude(101325.0f - 12.0f, 101325.0f), 1.0f, 0.05f);
}
