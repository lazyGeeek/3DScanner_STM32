#include "visualizer/links/commands.hpp"
#include "visualizer/sim/simulated_device.hpp"

#include <gtest/gtest.h>

#include <glm/glm.hpp>

#include <vector>

using Visualizer::Sim::SimulatedDevice;
using Visualizer::Sim::SimulationConfig;
namespace Commands = Visualizer::Links::Commands;

namespace
{
    std::vector<scanner_message> decode(const std::vector<std::uint8_t>& bytes)
    {
        scanner_decoder decoder {};
        scanner_decoder_init(&decoder);
        std::vector<scanner_message> messages;
        scanner_message message {};
        for (const std::uint8_t byte : bytes)
            if (scanner_decoder_push(&decoder, byte, &message))
                messages.push_back(message);
        EXPECT_EQ(decoder.errors, 0U);
        return messages;
    }

    std::vector<std::uint8_t> encode(scanner_message message)
    {
        std::array<std::uint8_t, SCANNER_MAX_ENCODED> buffer {};
        const std::size_t length = scanner_encode(&message, buffer.data(), buffer.size());
        return { buffer.begin(), buffer.begin() + static_cast<std::ptrdiff_t>(length) };
    }

    std::size_t count(const std::vector<scanner_message>& messages, std::uint8_t type)
    {
        std::size_t n = 0;
        for (const auto& message : messages)
            n += message.type == type ? 1U : 0U;
        return n;
    }
} // namespace

TEST(SimulatedDevice, AnnouncesItselfAndStreams)
{
    SimulatedDevice device;
    device.Advance(1.0);
    const auto messages = decode(device.TakeOutput());

    ASSERT_FALSE(messages.empty());
    EXPECT_EQ(messages.front().type, SCANNER_MSG_INFO);
    EXPECT_EQ(messages.front().body.info.link, SCANNER_LINK_SIMULATOR);
    EXPECT_NEAR(static_cast<double>(count(messages, SCANNER_MSG_STATE)), 50.0, 1.0);
    for (const auto& message : messages)
        if (message.type == SCANNER_MSG_STATE)
            EXPECT_NE(message.body.state.flags & SCANNER_FLAG_SIMULATED, 0U);
}

TEST(SimulatedDevice, AnswersCommands)
{
    SimulatedDevice device;
    device.Advance(0.1);
    (void)device.TakeOutput();

    auto stream = Commands::SetStream(10, true);
    stream.seq = 7;
    auto bytes = encode(stream);
    const auto hello = encode(Commands::Hello());
    bytes.insert(bytes.end(), hello.begin(), hello.end());
    device.Receive(bytes);
    device.Advance(1.0);

    const auto messages = decode(device.TakeOutput());
    ASSERT_GE(messages.size(), 2U);
    EXPECT_EQ(messages[0].type, SCANNER_MSG_ACK);
    EXPECT_EQ(messages[0].body.ack.command, SCANNER_MSG_CMD_SET_STREAM);
    EXPECT_EQ(messages[0].body.ack.seq, 7);
    EXPECT_EQ(messages[0].body.ack.status, SCANNER_ACK_OK);
    EXPECT_EQ(messages[1].type, SCANNER_MSG_INFO);
    EXPECT_EQ(messages[1].body.info.stream_rate_hz, 10);
    EXPECT_EQ(messages[1].body.info.stream_kind, SCANNER_STREAM_COMPACT);
    EXPECT_NEAR(static_cast<double>(count(messages, SCANNER_MSG_STATE_COMPACT)), 10.0, 1.0);
    EXPECT_EQ(count(messages, SCANNER_MSG_STATE), 0U);

    auto bad = Commands::SetStream(0, false);
    bad.seq = 8;
    device.Receive(encode(bad));
    device.Step();
    const auto reply = decode(device.TakeOutput());
    ASSERT_FALSE(reply.empty());
    EXPECT_EQ(reply.front().body.ack.status, SCANNER_ACK_BAD_ARGUMENT);
}

TEST(SimulatedDevice, CastsRaysAtTheRoom)
{
    const SimulatedDevice device;
    EXPECT_NEAR(device.CastRay({ 0, 0, 0 }, { 1, 0, 0 }), 2.5f, 1e-5f);
    EXPECT_NEAR(device.CastRay({ 0, 0, 0 }, { 0, -1, 0 }), 2.0f, 1e-5f);
    EXPECT_NEAR(device.CastRay({ 0, 0, 0 }, glm::normalize(glm::vec3 { 0, 0, -1 })), 1.2f,
                1e-5f);
}

TEST(SimulatedDevice, FusionFollowsTheTruePath)
{
    SimulationConfig config;
    config.Seed = 42;
    config.MagPreCalibrated = false;
    SimulatedDevice device(config);

    // As a user would after the calibration procedure: remove the hard iron.
    const scanner_mag_correction correction {
        .offset = { config.MagHardIronCounts.x, config.MagHardIronCounts.y,
                    config.MagHardIronCounts.z },
        .scale = { 1.0f, 1.0f, 1.0f },
    };
    device.Receive(encode(Commands::SetMagCalibration(correction)));

    // Start-up gyro calibration (2 s), the first still period, the first leg
    // and its stop. Dead reckoning drifts with the square of time, so this
    // checks the right direction and rough size, not centimetres.
    device.Advance(2.0 + static_cast<double>(config.StartStill + config.MoveTime +
                                             config.PauseTime));
    const auto truth = device.GetTruePose();
    const scanner_nav& nav = device.GetNavigation();
    const glm::vec3 estimate { nav.position[0], nav.position[1], nav.position[2] };
    const glm::quat orientation { nav.ahrs.q[0], nav.ahrs.q[1], nav.ahrs.q[2], nav.ahrs.q[3] };

    ASSERT_GT(glm::length(truth.Position), 0.8f); // it did move
    EXPECT_LT(glm::length(estimate - truth.Position), 0.6f)
        << "estimate " << estimate.x << ' ' << estimate.y << ' ' << estimate.z << ", truth "
        << truth.Position.x << ' ' << truth.Position.y << ' ' << truth.Position.z;
    const glm::vec3 along = glm::normalize(truth.Position);
    EXPECT_GT(glm::dot(estimate, along), 0.5f * glm::length(truth.Position));
    EXPECT_TRUE(nav.stationary);

    const float angle = 2.0f * std::acos(std::min(1.0f, std::abs(glm::dot(orientation,
                                                                          truth.Orientation))));
    EXPECT_LT(glm::degrees(angle), 1.0f);
}

TEST(SimulatedDevice, FreezesWhileTheGyroIsCalibrated)
{
    SimulatedDevice device;
    device.Advance(3.0);
    device.Receive(encode(Commands::CalibrateGyro(400)));
    device.Step();
    const glm::vec3 before = device.GetTruePose().Position;
    device.Advance(1.0);
    EXPECT_EQ(device.GetTruePose().Position, before);

    device.Advance(2.0);
    const scanner_nav& nav = device.GetNavigation();
    const glm::vec3 bias { nav.gyro_bias[0], nav.gyro_bias[1], nav.gyro_bias[2] };
    EXPECT_LT(glm::length(bias - device.GetConfig().GyroBias), 0.002f);
}
