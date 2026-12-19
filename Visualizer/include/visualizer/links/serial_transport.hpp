#pragma once

#include "visualizer/links/transport.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace Visualizer::Links
{
    // A serial port: the device's USB CDC port, or the USB-UART adapter of the
    // HC-12 radio on the PC side. 8N1, no flow control.
    class SerialTransport final : public ITransport
    {
    public:
        SerialTransport(std::string port, std::uint32_t baudRate);
        ~SerialTransport() override;

        std::size_t Read(std::span<std::uint8_t> buffer,
                         std::chrono::milliseconds timeout) override;
        void Write(std::span<const std::uint8_t> data) override;
        [[nodiscard]] std::string Describe() const override;

        // Serial ports present now, e.g. /dev/ttyACM0 or COM3.
        [[nodiscard]] static std::vector<std::string> ListPorts();

        // Baud rates the transport accepts.
        [[nodiscard]] static std::span<const std::uint32_t> SupportedBaudRates();

    private:
        std::string m_port;
        std::uint32_t m_baudRate;
#if defined(_WIN32)
        void* m_handle = nullptr;
        std::uint32_t m_lastTimeoutMs = 0xFFFFFFFFu;
#else
        int m_fd = -1;
#endif
    };
} // namespace Visualizer::Links
