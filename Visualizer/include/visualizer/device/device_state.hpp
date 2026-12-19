#pragma once

#include <scanner/protocol.h>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include <array>
#include <cstdint>
#include <limits>
#include <optional>
#include <string_view>

namespace Visualizer::Device
{
    // How the device is reached. The values match scanner_link.
    enum class ELink : std::uint8_t
    {
        Usb = SCANNER_LINK_USB,
        WiFi = SCANNER_LINK_WIFI,
        Radio = SCANNER_LINK_RADIO,
        Simulator = SCANNER_LINK_SIMULATOR
    };

    [[nodiscard]] std::string_view ToString(ELink link);

    // The device's pose and sensors, decoded from a STATE or STATE_COMPACT
    // message. World frame: x = magnetic north, y = west, z = up.
    struct DeviceState
    {
        std::uint32_t TimeUs = 0;
        glm::quat Orientation { 1.0f, 0.0f, 0.0f, 0.0f }; // body -> world
        glm::vec3 Position { 0.0f };
        glm::vec3 Velocity { 0.0f };
        std::optional<float> Distance; // m along the body's +X axis

        std::array<std::int16_t, 3> AccelRaw {};
        std::array<std::int16_t, 3> GyroRaw {};
        std::array<std::int16_t, 3> MagRaw {}; // HMC5883L X, Y, Z counts

        float Temperature = std::numeric_limits<float>::quiet_NaN();
        float Pressure = std::numeric_limits<float>::quiet_NaN();
        float BaroAltitude = std::numeric_limits<float>::quiet_NaN();

        std::uint16_t Flags = 0;
        bool Compact = false; // pose only: raw sensors and baro are absent

        [[nodiscard]] bool Has(std::uint16_t flag) const;

        // Roll, pitch, yaw in degrees (ZYX).
        [[nodiscard]] glm::vec3 EulerDegrees() const;

        // The body's +X axis in the world frame: where the rangefinder points.
        [[nodiscard]] glm::vec3 Forward() const;

        // The world point the rangefinder's echo came from, if any.
        [[nodiscard]] std::optional<glm::vec3> HitPoint() const;

        [[nodiscard]] static DeviceState FromWire(const scanner_state& state,
                                                  bool compact);
        [[nodiscard]] scanner_state ToWire() const;
    };

    struct DeviceInfo
    {
        std::uint8_t ProtocolVersion = 0;
        std::uint8_t FirmwareMajor = 0;
        std::uint8_t FirmwareMinor = 0;
        ELink Link = ELink::Usb;
        std::uint16_t SampleRateHz = 0;
        std::uint16_t StreamRateHz = 0;
        bool CompactStream = false;
        std::uint16_t Sensors = 0; // SCANNER_FLAG_IMU_OK | MAG_OK | BARO_OK

        [[nodiscard]] static DeviceInfo FromWire(const scanner_info& info);
    };
} // namespace Visualizer::Device
