#include "visualizer/links/serial_transport.hpp"

#include <algorithm>
#include <array>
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
#include <windows.h>
#else
#include <cerrno>
#include <fcntl.h>
#include <filesystem>
#include <poll.h>
#include <termios.h>
#include <unistd.h>
#endif

namespace Visualizer::Links
{
    namespace
    {
        constexpr std::array BaudRates {
            9600U, 19200U, 38400U, 57600U, 115200U, 230400U, 460800U, 921600U,
        };

        void checkBaudRate(std::uint32_t baudRate)
        {
            if (std::ranges::find(BaudRates, baudRate) == BaudRates.end())
                throw std::invalid_argument(
                    std::format("Unsupported baud rate {}", baudRate));
        }
    } // namespace

    std::span<const std::uint32_t> SerialTransport::SupportedBaudRates()
    {
        return BaudRates;
    }

    std::string SerialTransport::Describe() const
    {
        return std::format("{} @ {}", m_port, m_baudRate);
    }

#if defined(_WIN32)

    // ---- Windows -------------------------------------------------------------------

    namespace
    {
        [[noreturn]] void throwLastError(const std::string& what)
        {
            throw std::system_error(static_cast<int>(GetLastError()),
                                    std::system_category(), what);
        }
    } // namespace

    SerialTransport::SerialTransport(std::string port, std::uint32_t baudRate)
        : m_port(std::move(port))
        , m_baudRate(baudRate)
    {
        checkBaudRate(baudRate);

        const std::string path =
            m_port.starts_with("\\\\.\\") ? m_port : "\\\\.\\" + m_port;
        HANDLE handle = CreateFileA(path.c_str(), GENERIC_READ | GENERIC_WRITE, 0,
                                    nullptr, OPEN_EXISTING, 0, nullptr);
        if (handle == INVALID_HANDLE_VALUE)
            throwLastError("Can't open " + m_port);
        m_handle = handle;

        DCB dcb {};
        dcb.DCBlength = sizeof dcb;
        if (!GetCommState(handle, &dcb)) {
            CloseHandle(handle);
            throwLastError("Can't read the settings of " + m_port);
        }
        dcb.BaudRate = baudRate;
        dcb.ByteSize = 8;
        dcb.Parity = NOPARITY;
        dcb.StopBits = ONESTOPBIT;
        dcb.fBinary = TRUE;
        dcb.fParity = FALSE;
        dcb.fOutxCtsFlow = FALSE;
        dcb.fOutxDsrFlow = FALSE;
        dcb.fDtrControl = DTR_CONTROL_ENABLE;
        dcb.fRtsControl = RTS_CONTROL_ENABLE;
        dcb.fOutX = FALSE;
        dcb.fInX = FALSE;
        if (!SetCommState(handle, &dcb)) {
            CloseHandle(handle);
            throwLastError("Can't configure " + m_port);
        }
        PurgeComm(handle, PURGE_RXCLEAR | PURGE_TXCLEAR);
    }

    SerialTransport::~SerialTransport()
    {
        CloseHandle(static_cast<HANDLE>(m_handle));
    }

    std::size_t SerialTransport::Read(std::span<std::uint8_t> buffer,
                                      std::chrono::milliseconds timeout)
    {
        HANDLE handle = static_cast<HANDLE>(m_handle);
        const auto timeoutMs = static_cast<std::uint32_t>(std::max<long long>(timeout.count(), 1));

        // Return at once with what is buffered, or wait up to the timeout for
        // the first byte.
        if (timeoutMs != m_lastTimeoutMs) {
            COMMTIMEOUTS timeouts {};
            timeouts.ReadIntervalTimeout = MAXDWORD;
            timeouts.ReadTotalTimeoutMultiplier = MAXDWORD;
            timeouts.ReadTotalTimeoutConstant = timeoutMs;
            timeouts.WriteTotalTimeoutConstant = 1000;
            if (!SetCommTimeouts(handle, &timeouts))
                throwLastError("Can't set the timeouts of " + m_port);
            m_lastTimeoutMs = timeoutMs;
        }

        DWORD read = 0;
        if (!ReadFile(handle, buffer.data(), static_cast<DWORD>(buffer.size()), &read, nullptr))
            throwLastError("Can't read from " + m_port);
        return read;
    }

    void SerialTransport::Write(std::span<const std::uint8_t> data)
    {
        HANDLE handle = static_cast<HANDLE>(m_handle);
        while (!data.empty()) {
            DWORD written = 0;
            if (!WriteFile(handle, data.data(), static_cast<DWORD>(data.size()), &written, nullptr))
                throwLastError("Can't write to " + m_port);
            if (written == 0)
                throw std::system_error(std::make_error_code(std::errc::timed_out),
                                        "Can't write to " + m_port);
            data = data.subspan(written);
        }
    }

    std::vector<std::string> SerialTransport::ListPorts()
    {
        std::vector<std::string> ports;
        std::array<char, 512> target {};
        for (int index = 1; index <= 255; ++index) {
            const std::string name = std::format("COM{}", index);
            if (QueryDosDeviceA(name.c_str(), target.data(), static_cast<DWORD>(target.size())) != 0)
                ports.push_back(name);
        }
        return ports;
    }

#else

    // ---- POSIX ---------------------------------------------------------------------

    namespace
    {
        [[noreturn]] void throwErrno(const std::string& what)
        {
            throw std::system_error(errno, std::generic_category(), what);
        }

        speed_t toSpeed(std::uint32_t baudRate)
        {
            switch (baudRate) {
            case 9600:
                return B9600;
            case 19200:
                return B19200;
            case 38400:
                return B38400;
            case 57600:
                return B57600;
            case 115200:
                return B115200;
            case 230400:
                return B230400;
#ifdef B460800
            case 460800:
                return B460800;
#endif
#ifdef B921600
            case 921600:
                return B921600;
#endif
            default:
                throw std::invalid_argument(
                    std::format("Baud rate {} is not available on this system", baudRate));
            }
        }
    } // namespace

    SerialTransport::SerialTransport(std::string port, std::uint32_t baudRate)
        : m_port(std::move(port))
        , m_baudRate(baudRate)
    {
        checkBaudRate(baudRate);
        const speed_t speed = toSpeed(baudRate);

        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-vararg)
        m_fd = ::open(m_port.c_str(), O_RDWR | O_NOCTTY | O_NONBLOCK | O_CLOEXEC);
        if (m_fd < 0)
            throwErrno("Can't open " + m_port);

        termios tty {};
        if (tcgetattr(m_fd, &tty) != 0) {
            const int error = errno;
            ::close(m_fd);
            throw std::system_error(error, std::generic_category(),
                                    m_port + " is not a serial port");
        }

        cfmakeraw(&tty);
        tty.c_cflag |= static_cast<tcflag_t>(CLOCAL);
        tty.c_cflag |= static_cast<tcflag_t>(CREAD);
        tty.c_cflag &= ~static_cast<tcflag_t>(CSTOPB);
#ifdef CRTSCTS
        tty.c_cflag &= ~static_cast<tcflag_t>(CRTSCTS);
#endif
        tty.c_cc[VMIN] = 0;
        tty.c_cc[VTIME] = 0;
        cfsetispeed(&tty, speed);
        cfsetospeed(&tty, speed);

        if (tcsetattr(m_fd, TCSANOW, &tty) != 0) {
            const int error = errno;
            ::close(m_fd);
            throw std::system_error(error, std::generic_category(),
                                    "Can't configure " + m_port);
        }
        tcflush(m_fd, TCIOFLUSH);
    }

    SerialTransport::~SerialTransport()
    {
        ::close(m_fd);
    }

    std::size_t SerialTransport::Read(std::span<std::uint8_t> buffer,
                                      std::chrono::milliseconds timeout)
    {
        pollfd descriptor { .fd = m_fd, .events = POLLIN, .revents = 0 };
        const int ready = ::poll(&descriptor, 1, static_cast<int>(timeout.count()));
        if (ready < 0) {
            if (errno == EINTR)
                return 0;
            throwErrno("Can't wait for " + m_port);
        }
        if (ready == 0)
            return 0;

        if ((static_cast<unsigned>(descriptor.revents) & static_cast<unsigned>(POLLIN)) == 0U)
            throw std::system_error(std::make_error_code(std::errc::no_such_device),
                                    m_port + " was disconnected");

        const ssize_t count = ::read(m_fd, buffer.data(), buffer.size());
        if (count < 0) {
            if (errno == EAGAIN || errno == EINTR)
                return 0;
            throwErrno("Can't read from " + m_port);
        }
        if (count == 0) // readable but empty: the other end hung up
            throw std::system_error(std::make_error_code(std::errc::no_such_device),
                                    m_port + " was disconnected");
        return static_cast<std::size_t>(count);
    }

    void SerialTransport::Write(std::span<const std::uint8_t> data)
    {
        while (!data.empty()) {
            const ssize_t count = ::write(m_fd, data.data(), data.size());
            if (count >= 0) {
                data = data.subspan(static_cast<std::size_t>(count));
                continue;
            }
            if (errno == EINTR)
                continue;
            if (errno != EAGAIN)
                throwErrno("Can't write to " + m_port);

            pollfd descriptor { .fd = m_fd, .events = POLLOUT, .revents = 0 };
            if (::poll(&descriptor, 1, 1000) <= 0)
                throw std::system_error(std::make_error_code(std::errc::timed_out),
                                        "Can't write to " + m_port);
        }
    }

    std::vector<std::string> SerialTransport::ListPorts()
    {
        static constexpr std::array Prefixes {
#if defined(__APPLE__)
            std::string_view { "cu." },
#else
            std::string_view { "ttyACM" }, std::string_view { "ttyUSB" },
            std::string_view { "ttyAMA" }, std::string_view { "rfcomm" },
#endif
        };

        std::vector<std::string> ports;
        std::error_code error;
        for (const auto& entry : std::filesystem::directory_iterator("/dev", error)) {
            const std::string name = entry.path().filename().string();
            if (std::ranges::any_of(Prefixes, [&](std::string_view prefix) {
                    return name.starts_with(prefix);
                }))
                ports.push_back(entry.path().string());
        }
        std::ranges::sort(ports);
        return ports;
    }

#endif
} // namespace Visualizer::Links
