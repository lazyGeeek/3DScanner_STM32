#pragma once

#include "visualizer/links/transport.hpp"
#include "visualizer/sim/simulated_device.hpp"

#include <chrono>
#include <deque>
#include <mutex>

namespace Visualizer::Links
{
    // A transport to a SimulatedDevice that runs in real time (scaled by
    // `speed`): Read() returns the frames it produced so far.
    class SimulatorTransport final : public ITransport
    {
    public:
        explicit SimulatorTransport(Sim::SimulationConfig config = {}, double speed = 1.0);

        std::size_t Read(std::span<std::uint8_t> buffer,
                         std::chrono::milliseconds timeout) override;
        void Write(std::span<const std::uint8_t> data) override;
        [[nodiscard]] std::string Describe() const override;

    private:
        using Clock = std::chrono::steady_clock;

        // Runs the device up to now; returns bytes waiting.
        std::size_t catchUp();

        mutable std::mutex m_mutex;
        Sim::SimulatedDevice m_device;
        double m_speed;
        Clock::time_point m_start;
        std::deque<std::uint8_t> m_pending;
    };
} // namespace Visualizer::Links
