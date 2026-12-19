#include "visualizer/links/udp_transport.hpp"

#include <format>
#include <stdexcept>
#include <system_error>
#include <utility>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <cerrno>
#include <netdb.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace Visualizer::Links
{
    namespace
    {
#if defined(_WIN32)
        using Socket = SOCKET;
        const Socket InvalidSocket = INVALID_SOCKET;

        int lastError()
        {
            return WSAGetLastError();
        }

        void closeSocket(Socket socket)
        {
            closesocket(socket);
        }

        int pollSocket(Socket socket, short events, std::chrono::milliseconds timeout)
        {
            WSAPOLLFD descriptor { socket, events, 0 };
            return WSAPoll(&descriptor, 1, static_cast<int>(timeout.count()));
        }

        // Winsock must be started once per process before any socket call.
        void startNetworking()
        {
            static const bool started = [] {
                WSADATA data {};
                return WSAStartup(MAKEWORD(2, 2), &data) == 0;
            }();
            if (!started)
                throw std::runtime_error("Can't start Winsock");
        }

        const std::error_category& socketCategory()
        {
            return std::system_category();
        }

        using IoLength = int;
#else
        using Socket = int;
        const Socket InvalidSocket = -1;

        int lastError()
        {
            return errno;
        }

        void closeSocket(Socket socket)
        {
            ::close(socket);
        }

        int pollSocket(Socket socket, short events, std::chrono::milliseconds timeout)
        {
            pollfd descriptor { .fd = socket, .events = events, .revents = 0 };
            return ::poll(&descriptor, 1, static_cast<int>(timeout.count()));
        }

        void startNetworking()
        {
        }

        const std::error_category& socketCategory()
        {
            return std::generic_category();
        }

        using IoLength = std::size_t;
#endif

        [[noreturn]] void throwSocketError(const std::string& what)
        {
            throw std::system_error(lastError(), socketCategory(), what);
        }

        Socket toSocket(std::uintptr_t handle)
        {
            return static_cast<Socket>(handle);
        }

        // "a.b.c.d:port" from network byte order.
        std::string formatAddress(const sockaddr_in& address)
        {
            const auto host = static_cast<std::uint32_t>(ntohl(address.sin_addr.s_addr));
            const auto port = static_cast<std::uint16_t>(ntohs(address.sin_port));
            return std::format("{}.{}.{}.{}:{}", host >> 24U, (host >> 16U) % 256U,
                               (host >> 8U) % 256U, host % 256U, port);
        }
    } // namespace

    sockaddr_in UdpTransport::toAddress(const Endpoint& endpoint)
    {
        sockaddr_in address {};
        address.sin_family = AF_INET;
        address.sin_addr.s_addr = endpoint.Address;
        address.sin_port = endpoint.Port;
        return address;
    }

    UdpTransport::UdpTransport(std::uint16_t port, std::optional<std::string> remoteHost)
        : m_port(port)
    {
        startNetworking();

        const Socket socket = ::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
        if (socket == InvalidSocket)
            throwSocketError("Can't create a UDP socket");
        m_socket = static_cast<std::uintptr_t>(socket);

        const int enable = 1;
        const auto* option = reinterpret_cast<const char*>(&enable); // NOLINT
        setsockopt(socket, SOL_SOCKET, SO_REUSEADDR, option, sizeof enable);
        setsockopt(socket, SOL_SOCKET, SO_BROADCAST, option, sizeof enable);

        sockaddr_in local {};
        local.sin_family = AF_INET;
        local.sin_addr.s_addr = htonl(INADDR_ANY);
        local.sin_port = htons(port);
        if (::bind(socket, reinterpret_cast<const sockaddr*>(&local), sizeof local) != 0) { // NOLINT
            const int error = lastError();
            closeSocket(socket);
            throw std::system_error(error, socketCategory(),
                                    std::format("Can't listen on UDP port {}", port));
        }

        sockaddr_in bound {};
        socklen_t length = sizeof bound;
        if (::getsockname(socket, reinterpret_cast<sockaddr*>(&bound), &length) == 0) // NOLINT
            m_port = ntohs(bound.sin_port);

        if (remoteHost && !remoteHost->empty()) {
            addrinfo hints {};
            hints.ai_family = AF_INET;
            hints.ai_socktype = SOCK_DGRAM;
            addrinfo* result = nullptr;
            const std::string service = std::to_string(m_port);
            if (::getaddrinfo(remoteHost->c_str(), service.c_str(), &hints, &result) != 0 ||
                result == nullptr) {
                closeSocket(socket);
                throw std::runtime_error("Can't resolve " + *remoteHost);
            }
            const auto* address = reinterpret_cast<const sockaddr_in*>(result->ai_addr); // NOLINT
            m_remote = Endpoint { .Address = address->sin_addr.s_addr,
                                  .Port = address->sin_port };
            ::freeaddrinfo(result);
        }
    }

    UdpTransport::~UdpTransport()
    {
        closeSocket(toSocket(m_socket));
    }

    std::size_t UdpTransport::Read(std::span<std::uint8_t> buffer,
                                   std::chrono::milliseconds timeout)
    {
        const Socket socket = toSocket(m_socket);
        const int ready = pollSocket(socket, POLLIN, timeout);
        if (ready < 0) {
#if !defined(_WIN32)
            if (errno == EINTR)
                return 0;
#endif
            throwSocketError("Can't wait for UDP data");
        }
        if (ready == 0)
            return 0;

        sockaddr_in sender {};
        socklen_t length = sizeof sender;
        const auto count = ::recvfrom(socket, reinterpret_cast<char*>(buffer.data()), // NOLINT
                                      static_cast<IoLength>(buffer.size()), 0,
                                      reinterpret_cast<sockaddr*>(&sender), &length); // NOLINT
        if (count < 0) {
#if defined(_WIN32)
            // A datagram larger than the buffer, or an ICMP "port unreachable"
            // from an earlier send: neither breaks the link.
            const int error = lastError();
            if (error == WSAEMSGSIZE || error == WSAECONNRESET)
                return 0;
#else
            if (errno == EINTR || errno == EAGAIN)
                return 0;
#endif
            throwSocketError("Can't receive UDP data");
        }

        {
            const std::scoped_lock lock(m_mutex);
            m_remote = Endpoint { .Address = sender.sin_addr.s_addr, .Port = sender.sin_port };
        }
        return static_cast<std::size_t>(count);
    }

    void UdpTransport::Write(std::span<const std::uint8_t> data)
    {
        std::optional<Endpoint> remote;
        {
            const std::scoped_lock lock(m_mutex);
            remote = m_remote;
        }
        if (!remote)
            return; // nobody to talk to yet

        const sockaddr_in target = toAddress(*remote);

        const auto count = ::sendto(toSocket(m_socket),
                                    reinterpret_cast<const char*>(data.data()), // NOLINT
                                    static_cast<IoLength>(data.size()), 0,
                                    reinterpret_cast<const sockaddr*>(&target), // NOLINT
                                    sizeof target);
        if (count < 0)
            throwSocketError("Can't send UDP data to " + formatAddress(target));
    }

    std::string UdpTransport::Describe() const
    {
        const auto remote = GetRemote();
        return remote ? std::format("UDP :{} <-> {}", m_port, *remote)
                      : std::format("UDP :{} (waiting for the device)", m_port);
    }

    std::uint16_t UdpTransport::GetLocalPort() const
    {
        return m_port;
    }

    std::optional<std::string> UdpTransport::GetRemote() const
    {
        const std::scoped_lock lock(m_mutex);
        if (!m_remote)
            return std::nullopt;
        return formatAddress(toAddress(*m_remote));
    }
} // namespace Visualizer::Links
