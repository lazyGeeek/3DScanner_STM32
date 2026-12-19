#include "visualizer/links/commands.hpp"
#include "visualizer/links/connection.hpp"
#include "visualizer/links/serial_transport.hpp"
#include "visualizer/links/simulator_transport.hpp"
#include "visualizer/links/udp_transport.hpp"

#include <gtest/gtest.h>

#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <array>
#include <chrono>
#include <cstdlib>
#include <memory>
#include <string>
#include <thread>
#include <vector>

using namespace std::chrono_literals;
using Visualizer::Device::ELink;
using Visualizer::Device::Session;
using Visualizer::Links::Connection;
using Visualizer::Links::SerialTransport;
using Visualizer::Links::SimulatorTransport;
using Visualizer::Links::UdpTransport;

namespace
{
    class FileDescriptor
    {
    public:
        explicit FileDescriptor(int fd)
            : m_fd(fd)
        {
        }
        ~FileDescriptor()
        {
            if (m_fd >= 0)
                ::close(m_fd);
        }
        FileDescriptor(const FileDescriptor&) = delete;
        FileDescriptor& operator=(const FileDescriptor&) = delete;
        FileDescriptor(FileDescriptor&&) = delete;
        FileDescriptor& operator=(FileDescriptor&&) = delete;

        [[nodiscard]] int Get() const { return m_fd; }

    private:
        int m_fd;
    };

    template <typename Predicate>
    bool waitFor(Predicate predicate, std::chrono::milliseconds timeout = 3s)
    {
        const auto end = std::chrono::steady_clock::now() + timeout;
        while (std::chrono::steady_clock::now() < end) {
            if (predicate())
                return true;
            std::this_thread::sleep_for(10ms);
        }
        return predicate();
    }

    std::vector<std::uint8_t> readFor(Visualizer::Links::ITransport& transport,
                                      std::size_t wanted)
    {
        std::vector<std::uint8_t> received;
        std::array<std::uint8_t, 256> buffer {};
        const auto end = std::chrono::steady_clock::now() + 2s;
        while (received.size() < wanted && std::chrono::steady_clock::now() < end) {
            const std::size_t n = transport.Read(buffer, 50ms);
            received.insert(received.end(), buffer.begin(),
                            buffer.begin() + static_cast<std::ptrdiff_t>(n));
        }
        return received;
    }
} // namespace

TEST(SerialTransport, TalksThroughAPseudoTerminal)
{
    const FileDescriptor master(::posix_openpt(O_RDWR | O_NOCTTY));
    ASSERT_GE(master.Get(), 0);
    ASSERT_EQ(::grantpt(master.Get()), 0);
    ASSERT_EQ(::unlockpt(master.Get()), 0);
    const std::string port = ::ptsname(master.Get());

    SerialTransport serial(port, 115200);
    EXPECT_NE(serial.Describe().find(port), std::string::npos);

    // Binary data, zeros included, both ways.
    const std::vector<std::uint8_t> toHost { 0x00, 0x11, 0x0A, 0x0D, 0xFF, 0x00, 0x7F };
    ASSERT_EQ(::write(master.Get(), toHost.data(), toHost.size()),
              static_cast<ssize_t>(toHost.size()));
    EXPECT_EQ(readFor(serial, toHost.size()), toHost);

    const std::vector<std::uint8_t> toDevice { 0x00, 0x03, 0x11, 0x0A, 0x00 };
    serial.Write(toDevice);
    std::array<std::uint8_t, 16> buffer {};
    std::size_t total = 0;
    for (int i = 0; i < 50 && total < toDevice.size(); ++i) {
        const ssize_t n = ::read(master.Get(), buffer.data() + total, buffer.size() - total);
        if (n > 0)
            total += static_cast<std::size_t>(n);
        else
            std::this_thread::sleep_for(10ms);
    }
    EXPECT_EQ(std::vector(buffer.begin(), buffer.begin() + static_cast<std::ptrdiff_t>(total)),
              toDevice);

    // Nothing to read: the timeout returns 0.
    std::array<std::uint8_t, 8> none {};
    const auto start = std::chrono::steady_clock::now();
    EXPECT_EQ(serial.Read(none, 50ms), 0U);
    EXPECT_GE(std::chrono::steady_clock::now() - start, 40ms);
}

TEST(SerialTransport, RejectsAMissingPort)
{
    EXPECT_THROW(SerialTransport("/dev/does-not-exist-scanner", 9600), std::system_error);
    EXPECT_FALSE(SerialTransport::SupportedBaudRates().empty());
}

TEST(UdpTransport, ReceivesAndRepliesToTheSender)
{
    UdpTransport udp(0); // any free port
    const std::uint16_t port = udp.GetLocalPort();
    ASSERT_NE(port, 0);
    EXPECT_FALSE(udp.GetRemote().has_value());

    // Nowhere to send yet: dropped quietly.
    const std::array<std::uint8_t, 2> early { 1, 2 };
    EXPECT_NO_THROW(udp.Write(early));

    const FileDescriptor device(::socket(AF_INET, SOCK_DGRAM, 0));
    ASSERT_GE(device.Get(), 0);
    sockaddr_in local {};
    local.sin_family = AF_INET;
    local.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    ASSERT_EQ(::bind(device.Get(), reinterpret_cast<const sockaddr*>(&local), sizeof local), 0);

    sockaddr_in target = local;
    target.sin_port = htons(port);
    const std::vector<std::uint8_t> datagram { 0x00, 0x05, 0x01, 0x02, 0x00 };
    ASSERT_EQ(::sendto(device.Get(), datagram.data(), datagram.size(), 0,
                       reinterpret_cast<const sockaddr*>(&target), sizeof target),
              static_cast<ssize_t>(datagram.size()));
    EXPECT_EQ(readFor(udp, datagram.size()), datagram);
    ASSERT_TRUE(udp.GetRemote().has_value());
    EXPECT_EQ(udp.GetRemote()->rfind("127.0.0.1:", 0), 0U);

    const std::vector<std::uint8_t> reply { 0x00, 0x02, 0x14, 0x00 };
    udp.Write(reply);
    std::array<std::uint8_t, 16> buffer {};
    const ssize_t n = ::recv(device.Get(), buffer.data(), buffer.size(), 0);
    ASSERT_EQ(n, static_cast<ssize_t>(reply.size()));
    EXPECT_EQ(std::vector(buffer.begin(), buffer.begin() + n), reply);
}

TEST(Connection, CollectsTheSimulatorStream)
{
    Session session;
    const auto connection = std::make_unique<Connection>(
        std::make_unique<SimulatorTransport>(Visualizer::Sim::SimulationConfig {}, 4.0),
        ELink::Simulator, session);

    ASSERT_TRUE(waitFor([&] {
        const auto snapshot = session.GetSnapshot();
        return snapshot.Info.has_value() && snapshot.States > 20;
    }));

    const auto stats = connection->GetStats();
    EXPECT_TRUE(stats.Alive);
    EXPECT_GT(stats.Frames, 20U);
    EXPECT_EQ(stats.FrameErrors, 0U);
    EXPECT_GT(stats.BytesReceived, 1000U);

    // A command goes out with a sequence number and is acknowledged.
    const auto seq = connection->Send(Visualizer::Links::Commands::ResetPose());
    ASSERT_TRUE(seq.has_value());
    ASSERT_TRUE(waitFor([&] {
        const auto ack = session.GetSnapshot().LastAck;
        return ack.has_value() && ack->seq == *seq;
    }));
    const auto ack = session.GetSnapshot().LastAck;
    ASSERT_TRUE(ack.has_value());
    EXPECT_EQ(ack->command, SCANNER_MSG_CMD_RESET_POSE);
}
