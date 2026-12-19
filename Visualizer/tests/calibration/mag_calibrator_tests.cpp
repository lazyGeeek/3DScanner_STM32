#include "visualizer/calibration/mag_calibrator.hpp"

#include <gtest/gtest.h>

#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>

#include <cmath>

using Visualizer::Calibration::MagCalibrator;

namespace
{
    // A field of radius 400 counts, distorted: hard iron and unequal axes.
    std::array<std::int16_t, 3> distorted(glm::vec3 direction)
    {
        const glm::vec3 offset { 120.0f, -80.0f, 45.0f };
        const glm::vec3 gain { 1.0f, 1.2f, 0.85f };
        const glm::vec3 raw = direction * 400.0f * gain + offset;
        return { static_cast<std::int16_t>(std::lround(raw.x)),
                 static_cast<std::int16_t>(std::lround(raw.y)),
                 static_cast<std::int16_t>(std::lround(raw.z)) };
    }
} // namespace

TEST(MagCalibrator, RecoversOffsetAndScaleFromASphere)
{
    MagCalibrator calibrator;
    EXPECT_FALSE(calibrator.Compute().has_value());

    for (int i = 0; i < 40; ++i) {
        const float polar = glm::pi<float>() * (static_cast<float>(i) + 0.5f) / 40.0f;
        for (int j = 0; j < 40; ++j) {
            const float azimuth = glm::two_pi<float>() * static_cast<float>(j) / 40.0f;
            const glm::vec3 direction { std::sin(polar) * std::cos(azimuth),
                                        std::sin(polar) * std::sin(azimuth),
                                        std::cos(polar) };
            calibrator.AddSample(distorted(direction));
        }
    }

    EXPECT_EQ(calibrator.GetSampleCount(), 1600U);
    EXPECT_GT(calibrator.GetCoverage(), 0.95f);

    const auto correction = calibrator.Compute();
    ASSERT_TRUE(correction.has_value());
    EXPECT_NEAR(correction->offset[0], 120.0f, 3.0f);
    EXPECT_NEAR(correction->offset[1], -80.0f, 3.0f);
    EXPECT_NEAR(correction->offset[2], 45.0f, 3.0f);

    // Corrected readings have the same length in every direction.
    for (const glm::vec3 direction : { glm::vec3 { 1, 0, 0 }, glm::vec3 { 0, 1, 0 },
                                       glm::vec3 { 0, 0, 1 },
                                       glm::normalize(glm::vec3 { 1, -1, 1 }) }) {
        const auto raw = distorted(direction);
        const std::array in { static_cast<float>(raw[0]), static_cast<float>(raw[1]),
                              static_cast<float>(raw[2]) };
        std::array<float, 3> out {};
        scanner_mag_correction_apply(&*correction, in.data(), out.data());
        const float length = glm::length(glm::vec3 { out[0], out[1], out[2] });
        EXPECT_NEAR(length / 400.0f, 1.0f, 0.03f);
    }

    calibrator.Reset();
    EXPECT_EQ(calibrator.GetSampleCount(), 0U);
    EXPECT_FLOAT_EQ(calibrator.GetCoverage(), 0.0f);
}

TEST(MagCalibrator, FlatTurnsGiveLowCoverage)
{
    MagCalibrator calibrator;
    for (int j = 0; j < 360; ++j) {
        const float azimuth = glm::radians(static_cast<float>(j));
        calibrator.AddSample(distorted({ std::cos(azimuth), std::sin(azimuth), 0.0f }));
    }
    EXPECT_LT(calibrator.GetCoverage(), 0.5f);
}

TEST(MagCalibrator, IgnoresOverflowReadings)
{
    MagCalibrator calibrator;
    calibrator.AddSample({ SCANNER_HMC5883L_OVERFLOW, 10, 10 });
    EXPECT_EQ(calibrator.GetSampleCount(), 0U);
}
