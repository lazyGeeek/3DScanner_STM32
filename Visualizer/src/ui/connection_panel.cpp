#include "visualizer/ui/connection_panel.hpp"

#include "visualizer/links/commands.hpp"
#include "visualizer/links/serial_transport.hpp"

#include <imgui.h>

#include <algorithm>
#include <array>
#include <exception>
#include <format>

namespace Visualizer::Ui
{
    namespace
    {
        using Device::ELink;

        constexpr std::array Links { ELink::Usb, ELink::WiFi, ELink::Radio, ELink::Simulator };

        const char* linkLabel(ELink link)
        {
            switch (link) {
            case ELink::Usb:
                return "USB (COM port)";
            case ELink::WiFi:
                return "Wi-Fi (ESP-01, UDP)";
            case ELink::Radio:
                return "Radio (HC-12)";
            case ELink::Simulator:
                return "Simulator";
            }
            return "?";
        }

        const char* commandName(std::uint8_t type)
        {
            switch (type) {
            case SCANNER_MSG_CMD_RESET_POSE:
                return "Reset pose";
            case SCANNER_MSG_CMD_CALIBRATE_GYRO:
                return "Calibrate gyro";
            case SCANNER_MSG_CMD_SET_MAG_CAL:
                return "Set mag calibration";
            case SCANNER_MSG_CMD_SET_STREAM:
                return "Set stream";
            case SCANNER_MSG_CMD_HELLO:
                return "Hello";
            default:
                return "Command";
            }
        }

        const char* ackStatus(std::uint8_t status)
        {
            switch (status) {
            case SCANNER_ACK_OK:
                return "ok";
            case SCANNER_ACK_BAD_ARGUMENT:
                return "bad argument";
            case SCANNER_ACK_BUSY:
                return "busy";
            case SCANNER_ACK_UNSUPPORTED:
                return "unsupported";
            default:
                return "?";
            }
        }

        bool inputText(const char* label, std::string& value)
        {
            std::array<char, 256> buffer {};
            const auto count = std::min(value.size(), buffer.size() - 1);
            std::copy_n(value.begin(), count, buffer.begin());
            if (!ImGui::InputText(label, buffer.data(), buffer.size()))
                return false;
            value = buffer.data();
            return true;
        }

        void sensorTag(const char* label, bool present)
        {
            ImGui::SameLine();
            ImGui::TextColored(present ? ImVec4 { 0.3f, 0.9f, 0.4f, 1.0f }
                                       : ImVec4 { 0.9f, 0.3f, 0.3f, 1.0f },
                               "%s", label);
        }
    } // namespace

    ConnectionPanel::ConnectionPanel(AppContext& context)
        : m_context(context)
    {
        refreshPorts();
    }

    void ConnectionPanel::refreshPorts()
    {
        m_ports = Links::SerialTransport::ListPorts();
    }

    void ConnectionPanel::Draw()
    {
        ImGui::SetNextWindowPos({ 10.0f, 30.0f }, ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSize({ 360.0f, 420.0f }, ImGuiCond_FirstUseEver);
        if (ImGui::Begin("Connection")) {
            if (m_context.GetConnections().IsConnected())
                drawConnected();
            else
                drawSetup();

            if (!m_error.empty()) {
                ImGui::Separator();
                ImGui::PushTextWrapPos();
                ImGui::TextColored({ 1.0f, 0.4f, 0.4f, 1.0f }, "%s", m_error.c_str());
                ImGui::PopTextWrapPos();
            }
        }
        ImGui::End();
    }

    void ConnectionPanel::drawPortChooser(const char* label, std::string& port)
    {
        if (ImGui::BeginCombo(label, port.empty() ? "(choose)" : port.c_str())) {
            for (const std::string& each : m_ports)
                if (ImGui::Selectable(each.c_str(), each == port))
                    port = each;
            if (m_ports.empty())
                ImGui::TextDisabled("No serial ports found");
            ImGui::EndCombo();
        }
        ImGui::SameLine();
        if (ImGui::SmallButton("Refresh"))
            refreshPorts();
        inputText("Port path", port);
    }

    void ConnectionPanel::drawSetup()
    {
        Links::LinkSettings& settings = m_context.GetLinkSettings();

        if (ImGui::BeginCombo("Link", linkLabel(settings.Link))) {
            for (const ELink link : Links)
                if (ImGui::Selectable(linkLabel(link), link == settings.Link))
                    settings.Link = link;
            ImGui::EndCombo();
        }

        ImGui::Spacing();
        switch (settings.Link) {
        case ELink::Usb:
            ImGui::TextWrapped("The device's USB port (CDC). The baud rate doesn't matter "
                               "over USB.");
            drawPortChooser("Serial port", settings.UsbPort);
            break;

        case ELink::Radio: {
            ImGui::TextWrapped("The serial port of the HC-12 attached to this PC (USB-UART "
                               "adapter). Both HC-12 modules must use the same baud rate "
                               "and channel (default 9600, CH001).");
            drawPortChooser("Serial port", settings.RadioPort);
            const auto rates = Links::SerialTransport::SupportedBaudRates();
            const std::string current = std::to_string(settings.RadioBaudRate);
            if (ImGui::BeginCombo("Baud rate", current.c_str())) {
                for (const std::uint32_t rate : rates)
                    if (ImGui::Selectable(std::to_string(rate).c_str(),
                                          rate == settings.RadioBaudRate))
                        settings.RadioBaudRate = rate;
                ImGui::EndCombo();
            }
            break;
        }

        case ELink::WiFi: {
            ImGui::TextWrapped("The ESP-01 broadcasts UDP on the local network. Connect "
                               "the PC to the same network (or to the ESP-01's access "
                               "point).");
            int port = settings.UdpPort;
            if (ImGui::InputInt("UDP port", &port))
                settings.UdpPort = static_cast<std::uint16_t>(std::clamp(port, 1, 65535));
            inputText("Device address", settings.UdpDeviceHost);
            ImGui::TextDisabled("Optional: commands go to whoever sent the last packet.");
            break;
        }

        case ELink::Simulator: {
            ImGui::TextWrapped("A simulated scanner moving through a 5 x 4 m room. It runs "
                               "the same fusion code and protocol as the firmware.");
            auto speed = static_cast<float>(settings.SimulatorSpeed);
            if (ImGui::SliderFloat("Speed", &speed, 0.25f, 4.0f, "x%.2f"))
                settings.SimulatorSpeed = speed;
            break;
        }
        }

        int rate = settings.GetRate(settings.Link);
        if (ImGui::SliderInt("Rate (Hz)", &rate, 1,
                             Links::LinkSettings::MaxRate(settings.Link)))
            settings.SetRate(settings.Link, static_cast<std::uint16_t>(rate));
        if (Links::LinkSettings::UsesCompactStream(settings.Link))
            ImGui::TextDisabled("Compact frames: pose and distance only.");

        ImGui::Spacing();
        if (ImGui::Button("Connect", { -1.0f, 0.0f })) {
            m_error.clear();
            try {
                m_context.GetConnections().Connect(settings);
                m_context.SaveSettings();
            } catch (const std::exception& error) {
                m_error = error.what();
            }
        }
    }

    void ConnectionPanel::drawConnected()
    {
        Links::ConnectionManager& connections = m_context.GetConnections();
        const Links::Connection* connection = connections.GetConnection();
        const Links::ConnectionStats stats = connection->GetStats();
        const Device::SessionSnapshot snapshot = m_context.GetSession().GetSnapshot();

        ImGui::Text("%s", linkLabel(connection->GetLink()));
        ImGui::TextWrapped("%s", connection->Describe().c_str());

        if (!stats.Alive)
            ImGui::TextColored({ 1.0f, 0.4f, 0.4f, 1.0f }, "Link lost: %s",
                               stats.LastError.c_str());
        else if (snapshot.SecondsSinceState < 0.0)
            ImGui::TextColored({ 1.0f, 0.8f, 0.3f, 1.0f }, "Waiting for the device...");
        else if (snapshot.SecondsSinceState > 1.0)
            ImGui::TextColored({ 1.0f, 0.8f, 0.3f, 1.0f }, "No data for %.1f s",
                               snapshot.SecondsSinceState);
        else
            ImGui::TextColored({ 0.4f, 0.9f, 0.4f, 1.0f }, "Receiving %.1f states/s",
                               snapshot.StateRateHz);

        ImGui::Text("Received %llu B, %llu frames, %llu bad",
                    static_cast<unsigned long long>(stats.BytesReceived),
                    static_cast<unsigned long long>(stats.Frames),
                    static_cast<unsigned long long>(stats.FrameErrors));

        if (snapshot.Info) {
            const Device::DeviceInfo& info = *snapshot.Info;
            ImGui::Separator();
            ImGui::Text("Firmware %u.%u, protocol %u", info.FirmwareMajor, info.FirmwareMinor,
                        info.ProtocolVersion);
            ImGui::Text("Fusion %u Hz, stream %u Hz%s", info.SampleRateHz, info.StreamRateHz,
                        info.CompactStream ? " (compact)" : "");
            ImGui::Text("Sensors:");
            sensorTag("MPU6050", (info.Sensors & SCANNER_FLAG_IMU_OK) != 0);
            sensorTag("HMC5883L", (info.Sensors & SCANNER_FLAG_MAG_OK) != 0);
            sensorTag("MS5611", (info.Sensors & SCANNER_FLAG_BARO_OK) != 0);
        }

        ImGui::Separator();
        if (ImGui::Button("Reset pose")) {
            connections.Send(Links::Commands::ResetPose());
            m_context.GetSession().ClearGeometry();
        }
        ImGui::SameLine();
        if (ImGui::Button("Calibrate gyro"))
            connections.Send(Links::Commands::CalibrateGyro());
        ImGui::SameLine();
        if (ImGui::Button("Ping"))
            connections.Send(Links::Commands::Hello());
        ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
        ImGui::TextWrapped("Keep the device still while the gyro is calibrated (2 s).");
        ImGui::PopStyleColor();

        Links::LinkSettings& settings = m_context.GetLinkSettings();
        const ELink link = connection->GetLink();
        int rate = connections.GetStreamRate();
        if (ImGui::SliderInt("Rate (Hz)", &rate, 1, Links::LinkSettings::MaxRate(link))) {
            settings.SetRate(link, static_cast<std::uint16_t>(rate));
            connections.SetStreamRate(settings.GetRate(link));
        }

        if (snapshot.LastAck)
            ImGui::Text("Last reply: %s %s", commandName(snapshot.LastAck->command),
                        ackStatus(snapshot.LastAck->status));

        ImGui::Spacing();
        if (ImGui::Button("Disconnect", { -1.0f, 0.0f })) {
            connections.Disconnect();
            m_context.SaveSettings();
        }
    }
} // namespace Visualizer::Ui
