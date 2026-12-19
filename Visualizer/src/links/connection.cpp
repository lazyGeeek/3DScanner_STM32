#include "visualizer/links/connection.hpp"

#include "visualizer/links/commands.hpp"

#include <array>
#include <exception>
#include <utility>

namespace Visualizer::Links
{
    namespace
    {
        constexpr std::chrono::milliseconds ReadTimeout { 20 };
        constexpr std::chrono::seconds HelloInterval { 1 };
    } // namespace

    Connection::Connection(std::unique_ptr<ITransport> transport, Device::ELink link,
                           Device::Session& session, std::vector<scanner_message> onInfo)
        : m_transport(std::move(transport))
        , m_link(link)
        , m_session(session)
        , m_onInfo(std::move(onInfo))
    {
        m_thread = std::jthread([this](const std::stop_token& stop) { run(stop); });
    }

    Connection::~Connection()
    {
        m_thread.request_stop();
        if (m_thread.joinable())
            m_thread.join();
    }

    std::optional<std::uint8_t> Connection::Send(scanner_message message)
    {
        if (!m_alive)
            return std::nullopt;

        std::array<std::uint8_t, SCANNER_MAX_ENCODED> buffer {};
        std::size_t length = 0;
        {
            const std::scoped_lock lock(m_writeMutex);
            message.seq = m_seq++;
            length = scanner_encode(&message, buffer.data(), buffer.size());
            if (length == 0)
                return std::nullopt;

            try {
                m_transport->Write(std::span(buffer).first(length));
            } catch (const std::exception& error) {
                fail(error.what());
                return std::nullopt;
            }
        }

        m_bytesSent += length;
        ++m_commandsSent;
        return message.seq;
    }

    void Connection::SetOnInfo(std::vector<scanner_message> onInfo)
    {
        const std::scoped_lock lock(m_writeMutex);
        m_onInfo = std::move(onInfo);
    }

    void Connection::sendOnInfo()
    {
        std::vector<scanner_message> commands;
        {
            const std::scoped_lock lock(m_writeMutex);
            commands = m_onInfo;
        }
        for (const scanner_message& command : commands)
            Send(command);
    }

    void Connection::fail(const std::string& error)
    {
        {
            const std::scoped_lock lock(m_errorMutex);
            if (m_lastError.empty())
                m_lastError = error;
        }
        m_alive = false;
    }

    void Connection::run(const std::stop_token& stop)
    {
        scanner_decoder decoder {};
        scanner_decoder_init(&decoder);
        std::array<std::uint8_t, 1024> buffer {};
        auto lastHello = std::chrono::steady_clock::now() - HelloInterval;

        while (!stop.stop_requested() && m_alive) {
            if (!m_infoReceived) {
                const auto now = std::chrono::steady_clock::now();
                if (now - lastHello >= HelloInterval) {
                    lastHello = now;
                    Send(Commands::Hello());
                }
            }

            std::size_t count = 0;
            try {
                count = m_transport->Read(buffer, ReadTimeout);
            } catch (const std::exception& error) {
                fail(error.what());
                break;
            }
            m_bytesReceived += count;

            scanner_message message {};
            for (std::size_t i = 0; i < count; ++i) {
                const std::uint32_t errorsBefore = decoder.errors;
                if (scanner_decoder_push(&decoder, buffer.at(i), &message)) {
                    ++m_frames;
                    m_session.Apply(message);
                    if (message.type == SCANNER_MSG_INFO) {
                        m_infoReceived = true;
                        sendOnInfo();
                    }
                } else if (decoder.errors != errorsBefore) {
                    ++m_frameErrors;
                }
            }
        }
    }

    ConnectionStats Connection::GetStats() const
    {
        ConnectionStats stats {
            .BytesReceived = m_bytesReceived,
            .BytesSent = m_bytesSent,
            .Frames = m_frames,
            .FrameErrors = m_frameErrors,
            .CommandsSent = m_commandsSent,
            .Alive = m_alive,
            .LastError = {},
        };
        const std::scoped_lock lock(m_errorMutex);
        stats.LastError = m_lastError;
        return stats;
    }

    bool Connection::IsAlive() const
    {
        return m_alive;
    }

    Device::ELink Connection::GetLink() const
    {
        return m_link;
    }

    std::string Connection::Describe() const
    {
        return m_transport->Describe();
    }
} // namespace Visualizer::Links
