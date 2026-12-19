#include "visualizer/sim/simulated_device.hpp"

#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <utility>

namespace Visualizer::Sim
{
    namespace
    {
        constexpr double Pi = glm::pi<double>();
        constexpr std::uint8_t FirmwareMajor = 2;
        constexpr std::uint8_t FirmwareMinor = 0;
        constexpr std::uint16_t DefaultGyroCalibrationSamples = 400;

        // Earth's field in the world frame (x north, y west, z up), gauss.
        constexpr float EarthFieldNorth = 0.20f;
        constexpr float EarthFieldUp = -0.45f;

        constexpr float StartAltitude = 50.0f; // m above sea level
        constexpr float SeaLevelPressure = 101325.0f;
        constexpr std::uint64_t BaroDivider = 4;     // 50 Hz at 200 Hz
        constexpr std::uint64_t DistanceDivider = 10; // 20 Hz at 200 Hz
        constexpr float MinRange = 0.02f;
        constexpr float MaxRange = 4.0f;

        double smootherstep(double x)
        {
            x = std::clamp(x, 0.0, 1.0);
            return x * x * x * (x * (x * 6.0 - 15.0) + 10.0);
        }

        std::int16_t quantize(float value)
        {
            const float rounded = std::round(value);
            return static_cast<std::int16_t>(std::clamp(rounded, -32768.0f, 32767.0f));
        }

        glm::dvec3 pathPosition(double u)
        {
            const double theta = 2.0 * Pi * u / 6.0; // six stops per loop
            return { 1.2 * std::sin(theta), 0.8 * (1.0 - std::cos(theta)),
                     0.15 * std::sin(2.0 * theta) };
        }

        glm::dquat pathOrientation(double u)
        {
            const double theta = 2.0 * Pi * u / 6.0;
            // Sweep left and right while moving; level at every stop.
            const double yaw = theta + 0.7 * std::sin(2.0 * Pi * u);
            const double pitch = 0.25 * std::sin(Pi * u);
            const double roll = 0.1 * std::sin(2.0 * Pi * u);
            return glm::angleAxis(yaw, glm::dvec3 { 0.0, 0.0, 1.0 }) *
                   glm::angleAxis(pitch, glm::dvec3 { 0.0, 1.0, 0.0 }) *
                   glm::angleAxis(roll, glm::dvec3 { 1.0, 0.0, 0.0 });
        }
    } // namespace

    SimulatedDevice::SimulatedDevice(SimulationConfig config)
        : m_config(config)
        , m_random(config.Seed)
    {
        m_config.SampleRateHz = std::max<std::uint16_t>(m_config.SampleRateHz, 1);
        m_config.StreamRateHz =
            std::clamp<std::uint16_t>(m_config.StreamRateHz, 1, m_config.SampleRateHz);

        scanner_nav_init(&m_nav, nullptr);
        scanner_decoder_init(&m_decoder);
        scanner_mag_correction_identity(&m_magCorrection);
        if (m_config.MagPreCalibrated) {
            for (int i = 0; i < 3; ++i)
                m_magCorrection.offset[i] = m_config.MagHardIronCounts[i];
            m_magCalibrated = true;
        }
        emitInfo(); // like the firmware at power-up
    }

    TruePose SimulatedDevice::truth(double motionTime) const
    {
        const auto cycle = static_cast<double>(m_config.MoveTime + m_config.PauseTime);
        const auto pathParameter = [&](double t) {
            const double moving = t - static_cast<double>(m_config.StartStill);
            if (moving <= 0.0)
                return 0.0;
            const double index = std::floor(moving / cycle);
            const double phase = moving - index * cycle;
            return index + smootherstep(phase / static_cast<double>(m_config.MoveTime));
        };

        constexpr double h = 1e-3;
        const double u = pathParameter(motionTime);
        const double uBefore = pathParameter(motionTime - h);
        const double uAfter = pathParameter(motionTime + h);

        const glm::dvec3 p = pathPosition(u);
        const glm::dvec3 pBefore = pathPosition(uBefore);
        const glm::dvec3 pAfter = pathPosition(uAfter);

        const glm::dquat q = pathOrientation(u);
        const glm::dquat qBefore = pathOrientation(uBefore);
        const glm::dquat qAfter = pathOrientation(uAfter);

        // Body angular velocity: 2 conj(q) dq/dt.
        const glm::dquat derivative = (qAfter - qBefore) / (2.0 * h);
        const glm::dquat omega = 2.0 * (glm::conjugate(q) * derivative);

        return TruePose {
            .Position = glm::vec3(p),
            .Orientation = glm::quat(q),
            .Velocity = glm::vec3((pAfter - pBefore) / (2.0 * h)),
            .Acceleration = glm::vec3((pAfter - 2.0 * p + pBefore) / (h * h)),
            .AngularVelocity = glm::vec3 { omega.x, omega.y, omega.z },
        };
    }

    float SimulatedDevice::CastRay(glm::vec3 origin, glm::vec3 direction) const
    {
        float nearest = std::numeric_limits<float>::infinity();
        for (int axis = 0; axis < 3; ++axis) {
            if (std::abs(direction[axis]) < 1e-6f)
                continue;
            const float wall = direction[axis] > 0.0f ? m_config.RoomMax[axis]
                                                      : m_config.RoomMin[axis];
            const float t = (wall - origin[axis]) / direction[axis];
            if (t > 0.0f)
                nearest = std::min(nearest, t);
        }
        return std::isfinite(nearest) ? nearest : -1.0f;
    }

    float SimulatedDevice::noise(float sigma)
    {
        return sigma * m_normal(m_random);
    }

    void SimulatedDevice::sampleSensors(const TruePose& pose)
    {
        const glm::quat toBody = glm::conjugate(pose.Orientation);

        // MPU6050: specific force and angular rate, quantized.
        const glm::vec3 force =
            toBody * (pose.Acceleration + glm::vec3 { 0.0f, 0.0f, SCANNER_GRAVITY });
        const glm::vec3 rate = pose.AngularVelocity + m_config.GyroBias;
        for (int i = 0; i < 3; ++i) {
            const float accel = force[i] + noise(m_config.AccelNoise);
            const float gyro = rate[i] + noise(m_config.GyroNoise);
            m_state.accel_raw[i] = quantize(accel / SCANNER_GRAVITY * SCANNER_ACCEL_LSB_PER_G);
            m_state.gyro_raw[i] =
                quantize(glm::degrees(gyro) * SCANNER_GYRO_LSB_PER_DPS);
        }

        // HMC5883L: its axes are the MPU's negated on a GY-86 (the map is its
        // own inverse), plus a hard-iron offset.
        const glm::vec3 field = toBody * glm::vec3 { EarthFieldNorth, 0.0f, EarthFieldUp };
        for (int i = 0; i < 3; ++i) {
            const float counts = -field[i] * SCANNER_MAG_LSB_PER_GAUSS +
                                 m_config.MagHardIronCounts[i] + noise(m_config.MagNoiseCounts);
            m_state.mag_raw[i] = quantize(counts);
        }

        m_state.temperature = 24.5f;

        // MS5611 at 50 Hz.
        if (m_samples % BaroDivider == 0) {
            const float altitude = StartAltitude + pose.Position.z;
            m_pressure = SeaLevelPressure *
                             std::pow(1.0f - altitude / 44330.0f, 1.0f / 0.190295f) +
                         noise(m_config.PressureNoisePa);
            scanner_nav_update_baro(&m_nav, m_pressure);
        }

        // HC-SR04 along the body's +X at 20 Hz.
        if (m_samples % DistanceDivider == 0) {
            const glm::vec3 forward = pose.Orientation * glm::vec3 { 1.0f, 0.0f, 0.0f };
            const float range = CastRay(pose.Position, forward);
            const float measured = range + noise(m_config.DistanceNoise);
            m_distance = range > 0.0f && measured >= MinRange && measured <= MaxRange
                             ? measured
                             : -1.0f;
        }
    }

    void SimulatedDevice::Step()
    {
        const float dt = 1.0f / static_cast<float>(m_config.SampleRateHz);
        const bool calibrating = scanner_nav_is_calibrating(&m_nav);

        // A sample taken at t reports the interval that ends at t: the gyro
        // its average rate (the MPU6050 low-pass filters at 1 kHz), close to
        // the rate at the interval's middle. Navigation then holds the
        // orientation at t, the time of the accelerometer sample.
        if (!calibrating) // held still until the calibration ends
            m_motionTime += static_cast<double>(dt);
        TruePose pose = truth(m_motionTime);
        if (!calibrating)
            pose.AngularVelocity =
                truth(m_motionTime - 0.5 * static_cast<double>(dt)).AngularVelocity;
        else
            pose.Velocity = pose.Acceleration = pose.AngularVelocity = glm::vec3 { 0.0f };

        sampleSensors(pose);

        // The firmware's pipeline: raw counts -> SI -> navigation.
        std::array<float, 3> accel {};
        std::array<float, 3> gyro {};
        scanner_accel_to_si(m_state.accel_raw, accel.data());
        scanner_gyro_to_si(m_state.gyro_raw, gyro.data());

        const std::array<float, 3> magRaw {
            static_cast<float>(m_state.mag_raw[0]),
            static_cast<float>(m_state.mag_raw[1]),
            static_cast<float>(m_state.mag_raw[2]),
        };
        std::array<float, 3> magCorrected {};
        std::array<float, 3> mag {};
        scanner_mag_correction_apply(&m_magCorrection, magRaw.data(), magCorrected.data());
        scanner_axis_map_apply(&scanner_gy86_mag_to_imu, magCorrected.data(), mag.data());

        scanner_nav_update(&m_nav, accel.data(), gyro.data(), mag.data(), dt);

        ++m_samples;

        const std::uint64_t divider = m_config.SampleRateHz / m_config.StreamRateHz;
        if (m_samples % std::max<std::uint64_t>(divider, 1) == 0)
            emitState();
    }

    void SimulatedDevice::Advance(double seconds)
    {
        const auto samples =
            static_cast<std::uint64_t>(std::llround(seconds * m_config.SampleRateHz));
        for (std::uint64_t i = 0; i < samples; ++i)
            Step();
    }

    void SimulatedDevice::Receive(std::span<const std::uint8_t> bytes)
    {
        scanner_message message {};
        for (const std::uint8_t byte : bytes)
            if (scanner_decoder_push(&m_decoder, byte, &message))
                handle(message);
    }

    void SimulatedDevice::handle(const scanner_message& message)
    {
        switch (message.type) {
        case SCANNER_MSG_CMD_HELLO:
            emitInfo();
            break;

        case SCANNER_MSG_CMD_RESET_POSE:
            scanner_nav_reset_pose(&m_nav);
            emitAck(message.type, message.seq, SCANNER_ACK_OK);
            break;

        case SCANNER_MSG_CMD_CALIBRATE_GYRO: {
            const std::uint16_t samples = message.body.gyro_calibration.samples;
            scanner_nav_calibrate_gyro(&m_nav,
                                       samples > 0 ? samples : DefaultGyroCalibrationSamples);
            emitAck(message.type, message.seq, SCANNER_ACK_OK);
            break;
        }

        case SCANNER_MSG_CMD_SET_MAG_CAL: {
            const auto& calibration = message.body.mag_calibration;
            bool valid = true;
            for (int i = 0; i < 3; ++i)
                valid = valid && std::isfinite(calibration.offset[i]) &&
                        std::isfinite(calibration.scale[i]) && calibration.scale[i] > 0.0f;
            if (valid) {
                for (int i = 0; i < 3; ++i) {
                    m_magCorrection.offset[i] = calibration.offset[i];
                    m_magCorrection.scale[i] = calibration.scale[i];
                }
                m_magCalibrated = true;
            }
            emitAck(message.type, message.seq,
                    valid ? SCANNER_ACK_OK : SCANNER_ACK_BAD_ARGUMENT);
            break;
        }

        case SCANNER_MSG_CMD_SET_STREAM: {
            const auto& stream = message.body.stream;
            const bool valid = stream.rate_hz >= 1 && stream.rate_hz <= m_config.SampleRateHz &&
                               stream.kind <= SCANNER_STREAM_COMPACT;
            if (valid) {
                m_config.StreamRateHz = stream.rate_hz;
                m_config.Compact = stream.kind == SCANNER_STREAM_COMPACT;
            }
            emitAck(message.type, message.seq,
                    valid ? SCANNER_ACK_OK : SCANNER_ACK_BAD_ARGUMENT);
            break;
        }

        default: // device -> host messages, nothing to do
            break;
        }
    }

    void SimulatedDevice::emit(scanner_message& message)
    {
        message.seq = m_seq++;
        std::array<std::uint8_t, SCANNER_MAX_ENCODED> buffer {};
        const std::size_t length = scanner_encode(&message, buffer.data(), buffer.size());
        m_output.insert(m_output.end(), buffer.begin(),
                        buffer.begin() + static_cast<std::ptrdiff_t>(length));
    }

    void SimulatedDevice::emitState()
    {
        scanner_message message {};
        message.type = m_config.Compact ? SCANNER_MSG_STATE_COMPACT : SCANNER_MSG_STATE;

        scanner_state& state = message.body.state;
        state = m_state;
        state.time_us = static_cast<std::uint32_t>(
            m_samples * 1000000ULL / m_config.SampleRateHz);
        for (int i = 0; i < 4; ++i)
            state.quat[i] = m_nav.ahrs.q[i];
        for (int i = 0; i < 3; ++i) {
            state.position[i] = m_nav.position[i];
            state.velocity[i] = m_nav.velocity[i];
        }
        state.distance = m_distance;
        state.pressure = m_pressure;
        state.baro_altitude = m_nav.baro_altitude;

        std::uint16_t flags = SCANNER_FLAG_IMU_OK | SCANNER_FLAG_MAG_OK |
                              SCANNER_FLAG_BARO_OK | SCANNER_FLAG_SIMULATED;
        if (m_distance > 0.0f)
            flags |= SCANNER_FLAG_DISTANCE_VALID;
        if (m_nav.stationary)
            flags |= SCANNER_FLAG_STATIONARY;
        if (scanner_nav_is_calibrating(&m_nav))
            flags |= SCANNER_FLAG_GYRO_CALIBRATING;
        if (m_magCalibrated)
            flags |= SCANNER_FLAG_MAG_CALIBRATED;
        state.flags = flags;

        emit(message);
    }

    void SimulatedDevice::emitInfo()
    {
        scanner_message message {};
        message.type = SCANNER_MSG_INFO;
        message.body.info = scanner_info {
            .protocol_version = SCANNER_PROTOCOL_VERSION,
            .firmware_major = FirmwareMajor,
            .firmware_minor = FirmwareMinor,
            .link = SCANNER_LINK_SIMULATOR,
            .sample_rate_hz = m_config.SampleRateHz,
            .stream_rate_hz = m_config.StreamRateHz,
            .stream_kind = static_cast<std::uint8_t>(m_config.Compact ? SCANNER_STREAM_COMPACT
                                                                      : SCANNER_STREAM_FULL),
            .sensors = SCANNER_FLAG_IMU_OK | SCANNER_FLAG_MAG_OK | SCANNER_FLAG_BARO_OK,
        };
        emit(message);
    }

    void SimulatedDevice::emitAck(std::uint8_t command, std::uint8_t seq,
                                  scanner_ack_status status)
    {
        scanner_message message {};
        message.type = SCANNER_MSG_ACK;
        message.body.ack = scanner_ack {
            .command = command,
            .seq = seq,
            .status = static_cast<std::uint8_t>(status),
        };
        emit(message);
    }

    std::vector<std::uint8_t> SimulatedDevice::TakeOutput()
    {
        return std::exchange(m_output, {});
    }

    double SimulatedDevice::GetTime() const
    {
        return static_cast<double>(m_samples) / m_config.SampleRateHz;
    }

    TruePose SimulatedDevice::GetTruePose() const
    {
        return truth(m_motionTime);
    }

    const scanner_nav& SimulatedDevice::GetNavigation() const
    {
        return m_nav;
    }

    const SimulationConfig& SimulatedDevice::GetConfig() const
    {
        return m_config;
    }
} // namespace Visualizer::Sim
