#include "visualizer/links/commands.hpp"

namespace Visualizer::Links::Commands
{
    namespace
    {
        scanner_message make(scanner_msg_type type)
        {
            scanner_message message {};
            message.type = static_cast<std::uint8_t>(type);
            return message;
        }
    } // namespace

    scanner_message Hello()
    {
        return make(SCANNER_MSG_CMD_HELLO);
    }

    scanner_message ResetPose()
    {
        return make(SCANNER_MSG_CMD_RESET_POSE);
    }

    scanner_message CalibrateGyro(std::uint16_t samples)
    {
        scanner_message message = make(SCANNER_MSG_CMD_CALIBRATE_GYRO);
        message.body.gyro_calibration.samples = samples;
        return message;
    }

    scanner_message SetMagCalibration(const scanner_mag_correction& correction)
    {
        scanner_message message = make(SCANNER_MSG_CMD_SET_MAG_CAL);
        for (int i = 0; i < 3; ++i) {
            message.body.mag_calibration.offset[i] = correction.offset[i];
            message.body.mag_calibration.scale[i] = correction.scale[i];
        }
        return message;
    }

    scanner_message SetStream(std::uint16_t rateHz, bool compact)
    {
        scanner_message message = make(SCANNER_MSG_CMD_SET_STREAM);
        message.body.stream.rate_hz = rateHz;
        message.body.stream.kind =
            static_cast<std::uint8_t>(compact ? SCANNER_STREAM_COMPACT : SCANNER_STREAM_FULL);
        return message;
    }
} // namespace Visualizer::Links::Commands
