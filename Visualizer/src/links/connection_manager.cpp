#include "visualizer/links/connection_manager.hpp"

#include "visualizer/links/commands.hpp"
#include "visualizer/links/serial_transport.hpp"
#include "visualizer/links/simulator_transport.hpp"
#include "visualizer/links/udp_transport.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace Visualizer::Links
{
    using Device::ELink;

    // ---- LinkSettings -----------------------------------------------------------------

    std::uint16_t LinkSettings::DefaultRate(ELink link)
    {
        switch (link) {
        case ELink::Usb:
        case ELink::Simulator:
            return 50;
        case ELink::WiFi:
            return 25;
        case ELink::Radio:
            return 10;
        }
        return 20;
    }

    bool LinkSettings::UsesCompactStream(ELink link)
    {
        return link == ELink::Radio;
    }

    std::uint16_t LinkSettings::MaxRate(ELink link)
    {
        switch (link) {
        case ELink::Usb:
        case ELink::Simulator:
            return 200;
        case ELink::WiFi:
            return 50; // one AT+CIPSEND per frame
        case ELink::Radio:
            return 25; // ~32-byte frames at 9600 baud
        }
        return 50;
    }

    std::uint16_t LinkSettings::GetRate(ELink link) const
    {
        switch (link) {
        case ELink::Usb:
            return UsbRateHz;
        case ELink::WiFi:
            return WiFiRateHz;
        case ELink::Radio:
            return RadioRateHz;
        case ELink::Simulator:
            return SimulatorRateHz;
        }
        return DefaultRate(link);
    }

    void LinkSettings::SetRate(ELink link, std::uint16_t rateHz)
    {
        rateHz = std::clamp<std::uint16_t>(rateHz, 1, MaxRate(link));
        switch (link) {
        case ELink::Usb:
            UsbRateHz = rateHz;
            break;
        case ELink::WiFi:
            WiFiRateHz = rateHz;
            break;
        case ELink::Radio:
            RadioRateHz = rateHz;
            break;
        case ELink::Simulator:
            SimulatorRateHz = rateHz;
            break;
        }
    }

    void LinkSettings::Load(const Core::Settings& settings)
    {
        const auto link = settings.GetInt("link.type", std::to_underlying(Link));
        if (link >= 0 && std::cmp_less_equal(link, std::to_underlying(ELink::Simulator)))
            Link = static_cast<ELink>(link);

        UsbPort = settings.GetString("link.usb.port", UsbPort);
        UsbBaudRate = static_cast<std::uint32_t>(settings.GetInt("link.usb.baud", UsbBaudRate));
        RadioPort = settings.GetString("link.radio.port", RadioPort);
        RadioBaudRate =
            static_cast<std::uint32_t>(settings.GetInt("link.radio.baud", RadioBaudRate));
        UdpPort = static_cast<std::uint16_t>(
            std::clamp<long long>(settings.GetInt("link.udp.port", UdpPort), 0, 65535));
        UdpDeviceHost = settings.GetString("link.udp.device", UdpDeviceHost);
        SimulatorSpeed =
            std::clamp(settings.GetFloat("link.simulator.speed", SimulatorSpeed), 0.1, 10.0);

        for (const ELink each : { ELink::Usb, ELink::WiFi, ELink::Radio, ELink::Simulator }) {
            const std::string key =
                "link.rate." + std::to_string(std::to_underlying(each));
            const long long rate = settings.GetInt(key, GetRate(each));
            SetRate(each, static_cast<std::uint16_t>(std::clamp<long long>(rate, 1, 1000)));
        }
    }

    void LinkSettings::Store(Core::Settings& settings) const
    {
        settings.SetInt("link.type", std::to_underlying(Link));
        settings.SetString("link.usb.port", UsbPort);
        settings.SetInt("link.usb.baud", UsbBaudRate);
        settings.SetString("link.radio.port", RadioPort);
        settings.SetInt("link.radio.baud", RadioBaudRate);
        settings.SetInt("link.udp.port", UdpPort);
        settings.SetString("link.udp.device", UdpDeviceHost);
        settings.SetFloat("link.simulator.speed", SimulatorSpeed);
        for (const ELink each : { ELink::Usb, ELink::WiFi, ELink::Radio, ELink::Simulator })
            settings.SetInt("link.rate." + std::to_string(std::to_underlying(each)),
                            GetRate(each));
    }

    // ---- ConnectionManager --------------------------------------------------------------

    ConnectionManager::ConnectionManager(Device::Session& session)
        : m_session(session)
    {
    }

    void ConnectionManager::Connect(const LinkSettings& settings)
    {
        Disconnect();

        std::unique_ptr<ITransport> transport;
        switch (settings.Link) {
        case ELink::Usb:
            if (settings.UsbPort.empty())
                throw std::invalid_argument("Choose the device's USB serial port");
            transport = std::make_unique<SerialTransport>(settings.UsbPort, settings.UsbBaudRate);
            break;
        case ELink::Radio:
            if (settings.RadioPort.empty())
                throw std::invalid_argument("Choose the serial port of the PC-side HC-12");
            transport =
                std::make_unique<SerialTransport>(settings.RadioPort, settings.RadioBaudRate);
            break;
        case ELink::WiFi:
            transport = std::make_unique<UdpTransport>(
                settings.UdpPort, settings.UdpDeviceHost.empty()
                                      ? std::nullopt
                                      : std::optional<std::string>(settings.UdpDeviceHost));
            break;
        case ELink::Simulator: {
            Sim::SimulationConfig config;
            config.StreamRateHz = settings.GetRate(ELink::Simulator);
            transport = std::make_unique<SimulatorTransport>(config, settings.SimulatorSpeed);
            break;
        }
        }

        m_streamRate = settings.GetRate(settings.Link);
        m_compact = LinkSettings::UsesCompactStream(settings.Link);

        m_session.Reset();
        m_connection = std::make_unique<Connection>(std::move(transport), settings.Link,
                                                    m_session, makeOnInfo());
    }

    void ConnectionManager::Disconnect()
    {
        m_connection.reset();
    }

    bool ConnectionManager::IsConnected() const
    {
        return m_connection != nullptr;
    }

    const Connection* ConnectionManager::GetConnection() const
    {
        return m_connection.get();
    }

    std::optional<ELink> ConnectionManager::GetLink() const
    {
        if (!m_connection)
            return std::nullopt;
        return m_connection->GetLink();
    }

    std::optional<std::uint8_t> ConnectionManager::Send(const scanner_message& message)
    {
        if (!m_connection)
            return std::nullopt;
        return m_connection->Send(message);
    }

    std::vector<scanner_message> ConnectionManager::makeOnInfo() const
    {
        std::vector<scanner_message> commands { Commands::SetStream(m_streamRate, m_compact) };
        if (m_magCalibration)
            commands.push_back(Commands::SetMagCalibration(*m_magCalibration));
        return commands;
    }

    void ConnectionManager::refreshOnInfo()
    {
        if (m_connection)
            m_connection->SetOnInfo(makeOnInfo());
    }

    void ConnectionManager::SetMagCalibration(
        const std::optional<scanner_mag_correction>& correction)
    {
        m_magCalibration = correction;
        refreshOnInfo();

        if (correction) {
            Send(Commands::SetMagCalibration(*correction));
        } else {
            scanner_mag_correction identity {};
            scanner_mag_correction_identity(&identity);
            Send(Commands::SetMagCalibration(identity));
        }
    }

    const std::optional<scanner_mag_correction>& ConnectionManager::GetMagCalibration() const
    {
        return m_magCalibration;
    }

    void ConnectionManager::SetStreamRate(std::uint16_t rateHz)
    {
        m_streamRate = rateHz;
        refreshOnInfo();
        Send(Commands::SetStream(m_streamRate, m_compact));
    }

    std::uint16_t ConnectionManager::GetStreamRate() const
    {
        return m_streamRate;
    }
} // namespace Visualizer::Links
