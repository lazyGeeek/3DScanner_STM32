#include "visualizer/links/simulator_transport.hpp"

#include <algorithm>
#include <format>
#include <thread>

namespace Visualizer::Links
{
    namespace
    {
        // Never simulate more than this at once (e.g. after the debugger paused
        // the process): skip ahead instead.
        constexpr double MaxCatchUp = 0.5; // s
    } // namespace

    SimulatorTransport::SimulatorTransport(Sim::SimulationConfig config, double speed)
        : m_device(config)
        , m_speed(speed > 0.0 ? speed : 1.0)
        , m_start(Clock::now())
    {
    }

    std::size_t SimulatorTransport::catchUp()
    {
        const double target =
            std::chrono::duration<double>(Clock::now() - m_start).count() * m_speed;

        if (target - m_device.GetTime() > MaxCatchUp)
            m_start = Clock::now() -
                      std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(
                          (m_device.GetTime() + MaxCatchUp) / m_speed));

        const double until = std::min(target, m_device.GetTime() + MaxCatchUp);
        while (m_device.GetTime() < until)
            m_device.Step();

        const auto output = m_device.TakeOutput();
        m_pending.insert(m_pending.end(), output.begin(), output.end());
        return m_pending.size();
    }

    std::size_t SimulatorTransport::Read(std::span<std::uint8_t> buffer,
                                         std::chrono::milliseconds timeout)
    {
        const auto deadline = Clock::now() + timeout;
        for (;;) {
            {
                const std::scoped_lock lock(m_mutex);
                if (catchUp() > 0) {
                    const std::size_t count = std::min(buffer.size(), m_pending.size());
                    std::copy_n(m_pending.begin(), count, buffer.begin());
                    m_pending.erase(m_pending.begin(),
                                    m_pending.begin() + static_cast<std::ptrdiff_t>(count));
                    return count;
                }
            }

            const auto now = Clock::now();
            if (now >= deadline)
                return 0;
            std::this_thread::sleep_for(
                std::min<Clock::duration>(deadline - now, std::chrono::milliseconds(2)));
        }
    }

    void SimulatorTransport::Write(std::span<const std::uint8_t> data)
    {
        const std::scoped_lock lock(m_mutex);
        m_device.Receive(data);
    }

    std::string SimulatorTransport::Describe() const
    {
        const std::scoped_lock lock(m_mutex);
        return std::format("Simulator (seed {}, x{:.1f})", m_device.GetConfig().Seed, m_speed);
    }
} // namespace Visualizer::Links
