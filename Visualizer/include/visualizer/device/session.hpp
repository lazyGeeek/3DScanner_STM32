#pragma once

#include "visualizer/device/device_state.hpp"

#include <scanner/protocol.h>

#include <glm/glm.hpp>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <mutex>
#include <optional>
#include <vector>

namespace Visualizer::Device
{
    struct SessionLimits
    {
        std::size_t MaxTrajectoryPoints = 20000;
        float TrajectoryStep = 0.01f; // m between stored trajectory points
        std::size_t MaxCloudPoints = 60000;
        float MinRange = 0.02f; // m: closer echoes are dropped
        float MaxRange = 4.0f;  // m: the HC-SR04's useful range
    };

    // The trajectory and the rangefinder's hits, in the world frame.
    struct SessionGeometry
    {
        std::vector<glm::vec3> Trajectory;
        std::vector<glm::vec3> Cloud;
    };

    // A copy of what the session knows, for the UI thread.
    struct SessionSnapshot
    {
        std::optional<DeviceState> State;
        std::optional<DeviceInfo> Info;
        std::optional<scanner_ack> LastAck;
        std::uint64_t States = 0;   // state messages received
        double StateRateHz = 0.0;   // states received in the last second
        double SecondsSinceState = -1.0; // -1: none yet
        std::size_t TrajectoryPoints = 0;
        std::size_t CloudPoints = 0;
    };

    // What the device reported: the latest state, its trajectory and the point
    // cloud of rangefinder hits. Connections feed it from their reader threads;
    // the UI reads copies. All methods are thread-safe.
    class Session
    {
    public:
        using Clock = std::chrono::steady_clock;

        explicit Session(SessionLimits limits = {});

        // Applies a message from the device. Commands (host -> device) are
        // ignored.
        void Apply(const scanner_message& message, Clock::time_point now = Clock::now());

        [[nodiscard]] SessionSnapshot GetSnapshot(Clock::time_point now = Clock::now()) const;

        // Copies the geometry if it changed since `revision`, and updates
        // `revision`. Returns false (and copies nothing) otherwise.
        bool CopyGeometry(std::uint64_t& revision, SessionGeometry& geometry) const;

        [[nodiscard]] std::uint64_t GetGeometryRevision() const;

        // Drops the trajectory and the cloud.
        void ClearGeometry();

        // Forgets everything, as after a new connection.
        void Reset();

        [[nodiscard]] const SessionLimits& GetLimits() const;

    private:
        void applyState(const DeviceState& state, Clock::time_point now);
        static void appendBounded(std::vector<glm::vec3>& points, glm::vec3 point,
                                  std::size_t limit);

        SessionLimits m_limits;

        mutable std::mutex m_mutex;
        std::optional<DeviceState> m_state;
        std::optional<DeviceInfo> m_info;
        std::optional<scanner_ack> m_lastAck;
        std::uint64_t m_states = 0;
        [[nodiscard]] double rateAt(Clock::time_point now) const;

        static constexpr std::size_t MaxArrivals = 512; // > 1 s at the fastest rate
        std::deque<Clock::time_point> m_arrivals;
        std::optional<Clock::time_point> m_lastStateTime;

        SessionGeometry m_geometry;
        std::uint64_t m_geometryRevision = 1;
    };
} // namespace Visualizer::Device
