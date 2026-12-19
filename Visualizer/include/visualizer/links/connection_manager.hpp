#pragma once

#include "visualizer/core/settings.hpp"
#include "visualizer/device/device_state.hpp"
#include "visualizer/device/session.hpp"
#include "visualizer/links/connection.hpp"

#include <scanner/protocol.h>
#include <scanner/sensors.h>

#include <cstdint>
#include <memory>
#include <optional>
#include <string>

namespace Visualizer::Links
{
    // How to reach the device over each link.
    struct LinkSettings
    {
        Device::ELink Link = Device::ELink::Simulator;

        std::string UsbPort;            // the device's USB CDC port
        std::uint32_t UsbBaudRate = 115200;

        std::string RadioPort;          // the PC-side HC-12's USB-UART adapter
        std::uint32_t RadioBaudRate = 9600;

        std::uint16_t UdpPort = SCANNER_UDP_PORT;
        std::string UdpDeviceHost;      // optional: the ESP-01's address

        double SimulatorSpeed = 1.0;

        // State messages per second and kind, per link (see Default*()).
        std::uint16_t UsbRateHz = DefaultRate(Device::ELink::Usb);
        std::uint16_t WiFiRateHz = DefaultRate(Device::ELink::WiFi);
        std::uint16_t RadioRateHz = DefaultRate(Device::ELink::Radio);
        std::uint16_t SimulatorRateHz = DefaultRate(Device::ELink::Simulator);

        [[nodiscard]] std::uint16_t GetRate(Device::ELink link) const;
        void SetRate(Device::ELink link, std::uint16_t rateHz);

        // The radio's 9600 baud carry ~25 compact frames per second at most.
        [[nodiscard]] static std::uint16_t DefaultRate(Device::ELink link);
        [[nodiscard]] static bool UsesCompactStream(Device::ELink link);
        [[nodiscard]] static std::uint16_t MaxRate(Device::ELink link);

        void Load(const Core::Settings& settings);
        void Store(Core::Settings& settings) const;
    };

    // Owns the one live connection and what is sent to the device whenever it
    // reports in: the stream rate for the link and the magnetometer calibration.
    class ConnectionManager
    {
    public:
        explicit ConnectionManager(Device::Session& session);

        // Opens the link in `settings.Link`. Throws (std::system_error,
        // std::runtime_error, std::invalid_argument) if it can't be opened.
        void Connect(const LinkSettings& settings);
        void Disconnect();

        [[nodiscard]] bool IsConnected() const;
        [[nodiscard]] const Connection* GetConnection() const;
        [[nodiscard]] std::optional<Device::ELink> GetLink() const;

        // Sends a command now; nullopt if not connected or the link failed.
        std::optional<std::uint8_t> Send(const scanner_message& message);

        // Stored and sent on every (re)connection; also sent now if connected.
        void SetMagCalibration(const std::optional<scanner_mag_correction>& correction);
        [[nodiscard]] const std::optional<scanner_mag_correction>& GetMagCalibration() const;

        void SetStreamRate(std::uint16_t rateHz);
        [[nodiscard]] std::uint16_t GetStreamRate() const;

    private:
        [[nodiscard]] std::vector<scanner_message> makeOnInfo() const;
        void refreshOnInfo();

        Device::Session& m_session;
        std::unique_ptr<Connection> m_connection;
        std::optional<scanner_mag_correction> m_magCalibration;
        std::uint16_t m_streamRate = 50;
        bool m_compact = false;
    };
} // namespace Visualizer::Links
