#include "visualizer/device/session.hpp"

#include <gtest/gtest.h>

#include <glm/gtc/constants.hpp>

#include <chrono>

using Visualizer::Device::DeviceInfo;
using Visualizer::Device::DeviceState;
using Visualizer::Device::ELink;
using Visualizer::Device::Session;
using Visualizer::Device::SessionGeometry;
using Visualizer::Device::SessionLimits;

namespace
{
    scanner_message stateMessage(glm::vec3 position, float distance = -1.0f)
    {
        DeviceState state;
        state.Position = position;
        if (distance >= 0.0f)
            state.Distance = distance;
        state.Flags = SCANNER_FLAG_IMU_OK;

        scanner_message message {};
        message.type = SCANNER_MSG_STATE;
        message.body.state = state.ToWire();
        return message;
    }
} // namespace

TEST(DeviceState, RoundTripsThroughTheWireFormat)
{
    DeviceState state;
    state.TimeUs = 5000;
    state.Orientation = glm::angleAxis(0.7f, glm::normalize(glm::vec3 { 1.0f, 2.0f, 3.0f }));
    state.Position = { 1.0f, -2.0f, 0.5f };
    state.Velocity = { 0.1f, 0.2f, -0.3f };
    state.Distance = 1.5f;
    state.AccelRaw = { 1, -2, 8192 };
    state.MagRaw = { 100, -200, 300 };
    state.Pressure = 100000.0f;

    const DeviceState back = DeviceState::FromWire(state.ToWire(), false);
    EXPECT_EQ(back.TimeUs, state.TimeUs);
    EXPECT_NEAR(glm::dot(back.Orientation, state.Orientation), 1.0f, 1e-6f);
    EXPECT_EQ(back.Position, state.Position);
    ASSERT_TRUE(back.Distance.has_value());
    EXPECT_FLOAT_EQ(*back.Distance, 1.5f);
    EXPECT_TRUE(back.Has(SCANNER_FLAG_DISTANCE_VALID));
    EXPECT_EQ(back.AccelRaw, state.AccelRaw);
    EXPECT_EQ(back.MagRaw, state.MagRaw);
    EXPECT_FLOAT_EQ(back.Pressure, 100000.0f);
}

TEST(DeviceState, HitPointLiesAlongTheBodyXAxis)
{
    DeviceState state;
    state.Position = { 1.0f, 1.0f, 1.0f };
    state.Orientation = glm::angleAxis(glm::half_pi<float>(), glm::vec3 { 0.0f, 0.0f, 1.0f });
    EXPECT_FALSE(state.HitPoint().has_value());

    state.Distance = 2.0f;
    const auto hit = state.HitPoint();
    ASSERT_TRUE(hit.has_value());
    EXPECT_NEAR(hit->x, 1.0f, 1e-5f);
    EXPECT_NEAR(hit->y, 3.0f, 1e-5f); // body +x faces world +y (west)
    EXPECT_NEAR(hit->z, 1.0f, 1e-5f);

    const glm::vec3 euler = state.EulerDegrees();
    EXPECT_NEAR(euler.z, 90.0f, 1e-3f);
}

TEST(Session, KeepsTheLatestStateAndBuildsGeometry)
{
    Session session;
    const auto start = Session::Clock::now();
    session.Apply(stateMessage({ 0.0f, 0.0f, 0.0f }, 1.0f), start);
    session.Apply(stateMessage({ 0.005f, 0.0f, 0.0f }, 1.0f), start); // under the step:
                                                                      // no path point, but
                                                                      // a scan point
    session.Apply(stateMessage({ 0.5f, 0.0f, 0.0f }, 9.0f), start);  // beyond the range
    session.Apply(stateMessage({ 1.0f, 0.0f, 0.0f }, 0.01f), start); // too close

    const auto snapshot = session.GetSnapshot(start + std::chrono::milliseconds(500));
    ASSERT_TRUE(snapshot.State.has_value());
    EXPECT_FLOAT_EQ(snapshot.State->Position.x, 1.0f);
    EXPECT_EQ(snapshot.States, 4U);
    EXPECT_NEAR(snapshot.SecondsSinceState, 0.5, 1e-6);
    EXPECT_EQ(snapshot.TrajectoryPoints, 3U);
    EXPECT_EQ(snapshot.CloudPoints, 2U);

    SessionGeometry geometry;
    std::uint64_t revision = 0;
    ASSERT_TRUE(session.CopyGeometry(revision, geometry));
    ASSERT_EQ(geometry.Cloud.size(), 2U);
    EXPECT_NEAR(geometry.Cloud.front().x, 1.0f, 1e-6f); // 1 m along +x from the origin
    EXPECT_NEAR(geometry.Cloud.back().x, 1.005f, 1e-6f);
    EXPECT_FALSE(session.CopyGeometry(revision, geometry));

    session.ClearGeometry();
    EXPECT_TRUE(session.CopyGeometry(revision, geometry));
    EXPECT_TRUE(geometry.Trajectory.empty());
    EXPECT_TRUE(geometry.Cloud.empty());
    EXPECT_TRUE(session.GetSnapshot().State.has_value()); // the state stays
}

TEST(Session, BoundsTheGeometry)
{
    Session session(SessionLimits { .MaxTrajectoryPoints = 10,
                                    .TrajectoryStep = 0.0f,
                                    .MaxCloudPoints = 5 });
    for (int i = 0; i < 100; ++i)
        session.Apply(stateMessage({ static_cast<float>(i), 0.0f, 0.0f }, 1.0f));

    SessionGeometry geometry;
    std::uint64_t revision = 0;
    ASSERT_TRUE(session.CopyGeometry(revision, geometry));
    EXPECT_LE(geometry.Trajectory.size(), 10U);
    EXPECT_LE(geometry.Cloud.size(), 5U);
    ASSERT_FALSE(geometry.Trajectory.empty());
    EXPECT_FLOAT_EQ(geometry.Trajectory.back().x, 99.0f); // the newest are kept
}

TEST(Session, StoresInfoAndAcks)
{
    Session session;
    scanner_message info {};
    info.type = SCANNER_MSG_INFO;
    info.body.info.link = SCANNER_LINK_WIFI;
    info.body.info.stream_rate_hz = 25;
    info.body.info.sensors = SCANNER_FLAG_IMU_OK | SCANNER_FLAG_MAG_OK;
    session.Apply(info);

    scanner_message ack {};
    ack.type = SCANNER_MSG_ACK;
    ack.body.ack = { .command = SCANNER_MSG_CMD_RESET_POSE, .seq = 3, .status = SCANNER_ACK_OK };
    session.Apply(ack);

    auto snapshot = session.GetSnapshot();
    ASSERT_TRUE(snapshot.Info.has_value());
    EXPECT_EQ(snapshot.Info->Link, ELink::WiFi);
    EXPECT_EQ(snapshot.Info->StreamRateHz, 25);
    ASSERT_TRUE(snapshot.LastAck.has_value());
    EXPECT_EQ(snapshot.LastAck->seq, 3);
    EXPECT_FALSE(snapshot.State.has_value());
    EXPECT_LT(snapshot.SecondsSinceState, 0.0);

    session.Reset();
    snapshot = session.GetSnapshot();
    EXPECT_FALSE(snapshot.Info.has_value());
    EXPECT_FALSE(snapshot.LastAck.has_value());
}

TEST(Session, MeasuresTheStateRate)
{
    Session session;
    auto now = Session::Clock::now();
    for (int i = 0; i < 200; ++i) {
        session.Apply(stateMessage({ 0.0f, 0.0f, 0.0f }), now);
        now += std::chrono::milliseconds(20);
    }
    EXPECT_NEAR(session.GetSnapshot(now).StateRateHz, 50.0, 1.0);
}
