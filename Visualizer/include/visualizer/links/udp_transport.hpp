#pragma once

#include "visualizer/links/transport.hpp"

#include <cstdint>
#include <mutex>
#include <optional>
#include <string>

struct sockaddr_in;

namespace Visualizer::Links
{
    // UDP to the ESP-01. The device broadcasts to `port`; the transport listens
    // there and answers to whoever sent the last datagram (the ESP-01 then
    // switches to unicast to this PC). Before the first datagram arrives,
    // writes go to `remoteHost` if given, otherwise they are dropped.
    class UdpTransport final : public ITransport
    {
    public:
        explicit UdpTransport(std::uint16_t port,
                              std::optional<std::string> remoteHost = std::nullopt);
        ~UdpTransport() override;

        std::size_t Read(std::span<std::uint8_t> buffer,
                         std::chrono::milliseconds timeout) override;
        void Write(std::span<const std::uint8_t> data) override;
        [[nodiscard]] std::string Describe() const override;

        // The port actually bound (useful when 0 was requested).
        [[nodiscard]] std::uint16_t GetLocalPort() const;

        // "a.b.c.d:port" of the device, once it was heard from.
        [[nodiscard]] std::optional<std::string> GetRemote() const;

    private:
        struct Endpoint
        {
            std::uint32_t Address = 0; // network byte order
            std::uint16_t Port = 0;    // network byte order
        };

        static sockaddr_in toAddress(const Endpoint& endpoint);

        std::uint16_t m_port;
        std::uintptr_t m_socket;
        mutable std::mutex m_mutex;
        std::optional<Endpoint> m_remote;
    };
} // namespace Visualizer::Links
