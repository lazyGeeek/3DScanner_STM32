#include "visualizer/device/device_state.hpp"

#include <scanner/navigation.h>

#include <cmath>

namespace Visualizer::Device
{
    std::string_view ToString(ELink link)
    {
        switch (link) {
        case ELink::Usb:
            return "USB";
        case ELink::WiFi:
            return "Wi-Fi";
        case ELink::Radio:
            return "Radio";
        case ELink::Simulator:
            return "Simulator";
        }
        return "Unknown";
    }

    bool DeviceState::Has(std::uint16_t flag) const
    {
        return (Flags & flag) != 0;
    }

    glm::vec3 DeviceState::EulerDegrees() const
    {
        const std::array<float, 4> q { Orientation.w, Orientation.x,
                                       Orientation.y, Orientation.z };
        std::array<float, 3> euler {};
        scanner_quat_to_euler(q.data(), euler.data());
        return glm::degrees(glm::vec3 { euler[0], euler[1], euler[2] });
    }

    glm::vec3 DeviceState::Forward() const
    {
        return Orientation * glm::vec3 { 1.0f, 0.0f, 0.0f };
    }

    std::optional<glm::vec3> DeviceState::HitPoint() const
    {
        if (!Distance)
            return std::nullopt;
        return Position + Forward() * *Distance;
    }

    DeviceState DeviceState::FromWire(const scanner_state& state, bool compact)
    {
        DeviceState result;
        result.TimeUs = state.time_us;
        result.Orientation = glm::normalize(glm::quat {
            state.quat[0], state.quat[1], state.quat[2], state.quat[3] });
        result.Position = { state.position[0], state.position[1],
                            state.position[2] };
        result.Velocity = { state.velocity[0], state.velocity[1],
                            state.velocity[2] };
        result.Flags = state.flags;
        result.Compact = compact;

        if ((state.flags & SCANNER_FLAG_DISTANCE_VALID) != 0 &&
            std::isfinite(state.distance) && state.distance >= 0.0f)
            result.Distance = state.distance;

        for (std::size_t i = 0; i < 3; ++i) {
            result.AccelRaw.at(i) = state.accel_raw[i];
            result.GyroRaw.at(i) = state.gyro_raw[i];
            result.MagRaw.at(i) = state.mag_raw[i];
        }

        result.Temperature = state.temperature;
        result.Pressure = state.pressure;
        result.BaroAltitude = state.baro_altitude;
        return result;
    }

    scanner_state DeviceState::ToWire() const
    {
        scanner_state state {};
        state.time_us = TimeUs;
        state.quat[0] = Orientation.w;
        state.quat[1] = Orientation.x;
        state.quat[2] = Orientation.y;
        state.quat[3] = Orientation.z;
        for (int i = 0; i < 3; ++i) {
            const auto index = static_cast<std::size_t>(i);
            state.position[i] = Position[i];
            state.velocity[i] = Velocity[i];
            state.accel_raw[i] = AccelRaw.at(index);
            state.gyro_raw[i] = GyroRaw.at(index);
            state.mag_raw[i] = MagRaw.at(index);
        }
        state.distance = Distance.value_or(-1.0f);
        state.temperature = Temperature;
        state.pressure = Pressure;
        state.baro_altitude = BaroAltitude;
        // The flag follows Distance, so the two can't disagree on the wire.
        state.flags = Distance ? static_cast<std::uint16_t>(Flags | SCANNER_FLAG_DISTANCE_VALID)
                               : static_cast<std::uint16_t>(Flags & ~SCANNER_FLAG_DISTANCE_VALID);
        return state;
    }

    DeviceInfo DeviceInfo::FromWire(const scanner_info& info)
    {
        return DeviceInfo {
            .ProtocolVersion = info.protocol_version,
            .FirmwareMajor = info.firmware_major,
            .FirmwareMinor = info.firmware_minor,
            .Link = static_cast<ELink>(info.link),
            .SampleRateHz = info.sample_rate_hz,
            .StreamRateHz = info.stream_rate_hz,
            .CompactStream = info.stream_kind == SCANNER_STREAM_COMPACT,
            .Sensors = info.sensors,
        };
    }
} // namespace Visualizer::Device
