#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>

namespace Visualizer::Links
{
    // A byte stream to the device. A transport is open from construction to
    // destruction; constructors throw std::system_error (or
    // std::runtime_error) when the link can't be opened.
    //
    // One thread may call Read() while another calls Write().
    class ITransport
    {
    public:
        ITransport() = default;
        virtual ~ITransport() = default;

        ITransport(const ITransport&) = delete;
        ITransport& operator=(const ITransport&) = delete;
        ITransport(ITransport&&) = delete;
        ITransport& operator=(ITransport&&) = delete;

        // Waits up to `timeout` for data. Returns the number of bytes read, 0
        // on timeout. Throws std::system_error when the link breaks (for
        // example, the USB device was unplugged).
        virtual std::size_t Read(std::span<std::uint8_t> buffer,
                                 std::chrono::milliseconds timeout) = 0;

        // Sends all of `data`, or throws std::system_error.
        virtual void Write(std::span<const std::uint8_t> data) = 0;

        // For the UI, e.g. "/dev/ttyACM0 @ 115200".
        [[nodiscard]] virtual std::string Describe() const = 0;
    };
} // namespace Visualizer::Links
