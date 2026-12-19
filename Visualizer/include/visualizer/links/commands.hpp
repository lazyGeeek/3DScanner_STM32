#pragma once

#include <scanner/protocol.h>
#include <scanner/sensors.h>

#include <cstdint>

// Host -> device commands. Connection::Send() fills in the sequence number.
namespace Visualizer::Links::Commands
{
    [[nodiscard]] scanner_message Hello();
    [[nodiscard]] scanner_message ResetPose();

    // samples == 0: the device's default (about 2 s).
    [[nodiscard]] scanner_message CalibrateGyro(std::uint16_t samples = 0);

    [[nodiscard]] scanner_message SetMagCalibration(const scanner_mag_correction& correction);

    [[nodiscard]] scanner_message SetStream(std::uint16_t rateHz, bool compact);
} // namespace Visualizer::Links::Commands
