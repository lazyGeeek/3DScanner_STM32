#include "visualizer/device/session.hpp"

#include <algorithm>
#include <utility>

namespace Visualizer::Device
{
    Session::Session(SessionLimits limits)
        : m_limits(limits)
    {
    }

    void Session::Apply(const scanner_message& message, Clock::time_point now)
    {
        switch (message.type) {
        case SCANNER_MSG_STATE:
        case SCANNER_MSG_STATE_COMPACT:
            applyState(DeviceState::FromWire(message.body.state,
                                             message.type == SCANNER_MSG_STATE_COMPACT),
                       now);
            break;

        case SCANNER_MSG_INFO: {
            const std::scoped_lock lock(m_mutex);
            m_info = DeviceInfo::FromWire(message.body.info);
            break;
        }

        case SCANNER_MSG_ACK: {
            const std::scoped_lock lock(m_mutex);
            m_lastAck = message.body.ack;
            break;
        }

        default:
            break;
        }
    }

    double Session::rateAt(Clock::time_point now) const
    {
        constexpr auto Window = std::chrono::seconds(1);
        std::size_t count = 0;
        for (auto it = m_arrivals.rbegin(); it != m_arrivals.rend() && now - *it < Window; ++it)
            ++count;
        if (count == 0)
            return 0.0;

        // Before a full second of data, divide by the time actually covered.
        const auto oldest = m_arrivals.front();
        const double span = now - oldest < Window
                                ? std::chrono::duration<double>(now - oldest).count()
                                : 1.0;
        return span > 0.0 ? static_cast<double>(count) / span : 0.0;
    }

    void Session::applyState(const DeviceState& state, Clock::time_point now)
    {
        const std::scoped_lock lock(m_mutex);

        // Frames arrive in bursts (one read can hold several), so the rate is
        // a count over the last second, not the inverse of the last gap.
        m_arrivals.push_back(now);
        while (m_arrivals.size() > MaxArrivals)
            m_arrivals.pop_front();
        m_lastStateTime = now;
        ++m_states;

        bool changed = false;

        if (m_geometry.Trajectory.empty() ||
            glm::distance(m_geometry.Trajectory.back(), state.Position) >= m_limits.TrajectoryStep) {
            appendBounded(m_geometry.Trajectory, state.Position, m_limits.MaxTrajectoryPoints);
            changed = true;
        }

        if (state.Distance && *state.Distance >= m_limits.MinRange &&
            *state.Distance <= m_limits.MaxRange) {
            if (const auto hit = state.HitPoint()) {
                appendBounded(m_geometry.Cloud, *hit, m_limits.MaxCloudPoints);
                changed = true;
            }
        }

        if (changed)
            ++m_geometryRevision;

        m_state = state;
    }

    void Session::appendBounded(std::vector<glm::vec3>& points, glm::vec3 point,
                                std::size_t limit)
    {
        if (limit == 0)
            return;

        // Drop the oldest tenth at once, so that trimming stays cheap.
        if (points.size() >= limit) {
            const auto drop = static_cast<std::ptrdiff_t>(std::max<std::size_t>(limit / 10, 1));
            points.erase(points.begin(), points.begin() + drop);
        }
        points.push_back(point);
    }

    SessionSnapshot Session::GetSnapshot(Clock::time_point now) const
    {
        const std::scoped_lock lock(m_mutex);
        return SessionSnapshot {
            .State = m_state,
            .Info = m_info,
            .LastAck = m_lastAck,
            .States = m_states,
            .StateRateHz = rateAt(now),
            .SecondsSinceState =
                m_lastStateTime
                    ? std::chrono::duration<double>(now - *m_lastStateTime).count()
                    : -1.0,
            .TrajectoryPoints = m_geometry.Trajectory.size(),
            .CloudPoints = m_geometry.Cloud.size(),
        };
    }

    bool Session::CopyGeometry(std::uint64_t& revision, SessionGeometry& geometry) const
    {
        const std::scoped_lock lock(m_mutex);
        if (revision == m_geometryRevision)
            return false;

        geometry = m_geometry;
        revision = m_geometryRevision;
        return true;
    }

    std::uint64_t Session::GetGeometryRevision() const
    {
        const std::scoped_lock lock(m_mutex);
        return m_geometryRevision;
    }

    void Session::ClearGeometry()
    {
        const std::scoped_lock lock(m_mutex);
        m_geometry.Trajectory.clear();
        m_geometry.Cloud.clear();
        ++m_geometryRevision;
    }

    void Session::Reset()
    {
        const std::scoped_lock lock(m_mutex);
        m_state.reset();
        m_info.reset();
        m_lastAck.reset();
        m_states = 0;
        m_arrivals.clear();
        m_lastStateTime.reset();
        m_geometry.Trajectory.clear();
        m_geometry.Cloud.clear();
        ++m_geometryRevision;
    }

    const SessionLimits& Session::GetLimits() const
    {
        return m_limits;
    }
} // namespace Visualizer::Device
