#pragma once

#include "visualizer/device/device_state.hpp"
#include "visualizer/device/session.hpp"
#include "visualizer/links/transport.hpp"

#include <scanner/protocol.h>

#include <atomic>
#include <chrono>
#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

namespace Visualizer::Links
{
    struct ConnectionStats
    {
        std::uint64_t BytesReceived = 0;
        std::uint64_t BytesSent = 0;
        std::uint64_t Frames = 0;      // valid messages received
        std::uint64_t FrameErrors = 0; // dropped: CRC, COBS, size
        std::uint64_t CommandsSent = 0;
        bool Alive = false;            // the reader is running
        std::string LastError;         // why it stopped, if it did
    };

    // A live link to the device: a reader thread decodes frames from the
    // transport into the session, and Send() writes commands.
    //
    // Until the device's INFO arrives, a HELLO is sent every second (a UDP
    // link can only answer once the device was heard from). Every INFO (also
    // after the device restarts) is answered with `onInfo`, e.g. the stored
    // magnetometer calibration.
    class Connection
    {
    public:
        Connection(std::unique_ptr<ITransport> transport, Device::ELink link,
                   Device::Session& session, std::vector<scanner_message> onInfo = {});
        ~Connection();

        Connection(const Connection&) = delete;
        Connection& operator=(const Connection&) = delete;
        Connection(Connection&&) = delete;
        Connection& operator=(Connection&&) = delete;

        // Sends a command with the next sequence number, which it returns.
        // Returns nullopt if the link has failed.
        std::optional<std::uint8_t> Send(scanner_message message);

        // Replaces the commands sent after each INFO.
        void SetOnInfo(std::vector<scanner_message> onInfo);

        [[nodiscard]] ConnectionStats GetStats() const;
        [[nodiscard]] bool IsAlive() const;
        [[nodiscard]] Device::ELink GetLink() const;
        [[nodiscard]] std::string Describe() const;

    private:
        void run(const std::stop_token& stop);
        void fail(const std::string& error);
        void sendOnInfo();

        std::unique_ptr<ITransport> m_transport;
        Device::ELink m_link;
        Device::Session& m_session;

        std::mutex m_writeMutex;
        std::uint8_t m_seq = 0;
        std::vector<scanner_message> m_onInfo;

        mutable std::mutex m_errorMutex;
        std::string m_lastError;

        std::atomic<std::uint64_t> m_bytesReceived = 0;
        std::atomic<std::uint64_t> m_bytesSent = 0;
        std::atomic<std::uint64_t> m_frames = 0;
        std::atomic<std::uint64_t> m_frameErrors = 0;
        std::atomic<std::uint64_t> m_commandsSent = 0;
        std::atomic<bool> m_alive = true;
        std::atomic<bool> m_infoReceived = false;

        std::jthread m_thread; // last: stops first
    };
} // namespace Visualizer::Links
