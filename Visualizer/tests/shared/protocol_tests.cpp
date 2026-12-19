#include <scanner/protocol.h>

#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <cstdint>
#include <span>
#include <vector>

namespace
{
    std::vector<std::uint8_t> encode(const scanner_message& message)
    {
        std::array<std::uint8_t, SCANNER_MAX_ENCODED> buffer {};
        const std::size_t length = scanner_encode(&message, buffer.data(), buffer.size());
        return { buffer.begin(), buffer.begin() + static_cast<std::ptrdiff_t>(length) };
    }

    std::vector<scanner_message> decodeAll(std::span<const std::uint8_t> bytes,
                                           scanner_decoder* decoder = nullptr)
    {
        scanner_decoder local {};
        if (decoder == nullptr) {
            scanner_decoder_init(&local);
            decoder = &local;
        }
        std::vector<scanner_message> messages;
        scanner_message message {};
        for (const std::uint8_t byte : bytes)
            if (scanner_decoder_push(decoder, byte, &message))
                messages.push_back(message);
        return messages;
    }

    scanner_state sampleState()
    {
        scanner_state state {};
        state.time_us = 123456789U;
        state.quat[0] = 0.5f;
        state.quat[1] = -0.5f;
        state.quat[2] = 0.5f;
        state.quat[3] = -0.5f;
        state.position[0] = 1.25f;
        state.position[1] = -2.5f;
        state.position[2] = 0.125f;
        state.velocity[0] = 0.1f;
        state.velocity[1] = -0.2f;
        state.velocity[2] = 0.3f;
        state.distance = 1.234f;
        state.accel_raw[0] = -8192;
        state.accel_raw[1] = 100;
        state.accel_raw[2] = 32767;
        state.gyro_raw[0] = -32768;
        state.gyro_raw[1] = 0;
        state.gyro_raw[2] = 65;
        state.mag_raw[0] = -4096;
        state.mag_raw[1] = 200;
        state.mag_raw[2] = -300;
        state.temperature = 24.5f;
        state.pressure = 101325.0f;
        state.baro_altitude = -1.5f;
        state.flags = SCANNER_FLAG_IMU_OK | SCANNER_FLAG_DISTANCE_VALID;
        return state;
    }
} // namespace

TEST(Crc16, MatchesTheCcittFalseCheckValue)
{
    const std::array<std::uint8_t, 9> data { '1', '2', '3', '4', '5', '6', '7', '8', '9' };
    EXPECT_EQ(scanner_crc16(data.data(), data.size()), 0x29B1);
    EXPECT_EQ(scanner_crc16(nullptr, 0), 0xFFFF);
}

TEST(Cobs, EncodesTheReferenceExamples)
{
    struct Case
    {
        std::vector<std::uint8_t> Raw;
        std::vector<std::uint8_t> Encoded;
    };
    const std::vector<Case> cases {
        { .Raw = { 0x00 }, .Encoded = { 0x01, 0x01 } },
        { .Raw = { 0x00, 0x00 }, .Encoded = { 0x01, 0x01, 0x01 } },
        { .Raw = { 0x11, 0x22, 0x00, 0x33 }, .Encoded = { 0x03, 0x11, 0x22, 0x02, 0x33 } },
        { .Raw = { 0x11, 0x22, 0x33, 0x44 }, .Encoded = { 0x05, 0x11, 0x22, 0x33, 0x44 } },
        { .Raw = { 0x11, 0x00, 0x00, 0x00 }, .Encoded = { 0x02, 0x11, 0x01, 0x01, 0x01 } },
    };

    for (const Case& test : cases) {
        std::array<std::uint8_t, 16> out {};
        const std::size_t length =
            scanner_cobs_encode(test.Raw.data(), test.Raw.size(), out.data(), out.size());
        EXPECT_EQ(std::vector(out.begin(), out.begin() + static_cast<std::ptrdiff_t>(length)),
                  test.Encoded);

        std::array<std::uint8_t, 16> decoded {};
        const std::size_t decodedLength = scanner_cobs_decode(
            test.Encoded.data(), test.Encoded.size(), decoded.data(), decoded.size());
        ASSERT_NE(decodedLength, static_cast<std::size_t>(-1));
        EXPECT_EQ(std::vector(decoded.begin(),
                              decoded.begin() + static_cast<std::ptrdiff_t>(decodedLength)),
                  test.Raw);
    }
}

TEST(Cobs, RoundTripsLongRunsWithoutZeros)
{
    for (const std::size_t size : { 253U, 254U, 255U, 300U, 600U }) {
        std::vector<std::uint8_t> raw(size);
        for (std::size_t i = 0; i < size; ++i)
            raw[i] = static_cast<std::uint8_t>(1 + i % 255);
        raw[size / 2] = 0;

        std::vector<std::uint8_t> encoded(size + size / 254 + 2);
        const std::size_t length =
            scanner_cobs_encode(raw.data(), raw.size(), encoded.data(), encoded.size());
        ASSERT_GT(length, 0U) << size;
        for (std::size_t i = 0; i < length; ++i)
            ASSERT_NE(encoded[i], 0) << "zero at " << i << " for size " << size;

        std::vector<std::uint8_t> decoded(size);
        EXPECT_EQ(scanner_cobs_decode(encoded.data(), length, decoded.data(), decoded.size()),
                  size);
        EXPECT_EQ(decoded, raw);
    }
}

TEST(Cobs, RejectsMalformedInputAndSmallBuffers)
{
    const std::array<std::uint8_t, 3> withZero { 0x03, 0x00, 0x01 };
    std::array<std::uint8_t, 8> out {};
    EXPECT_EQ(scanner_cobs_decode(withZero.data(), withZero.size(), out.data(), out.size()),
              static_cast<std::size_t>(-1));

    const std::array<std::uint8_t, 2> truncated { 0x05, 0x11 };
    EXPECT_EQ(scanner_cobs_decode(truncated.data(), truncated.size(), out.data(), out.size()),
              static_cast<std::size_t>(-1));

    const std::array<std::uint8_t, 4> raw { 1, 2, 3, 4 };
    EXPECT_EQ(scanner_cobs_encode(raw.data(), raw.size(), out.data(), 3), 0U);
}

TEST(Protocol, PayloadSizes)
{
    EXPECT_EQ(scanner_payload_size(SCANNER_MSG_STATE), 80);
    EXPECT_EQ(scanner_payload_size(SCANNER_MSG_STATE_COMPACT), 28);
    EXPECT_EQ(scanner_payload_size(SCANNER_MSG_INFO), 11);
    EXPECT_EQ(scanner_payload_size(SCANNER_MSG_ACK), 3);
    EXPECT_EQ(scanner_payload_size(SCANNER_MSG_CMD_HELLO), 0);
    EXPECT_EQ(scanner_payload_size(0xEE), -1);

    // The largest frame fits the advertised bound.
    scanner_message message {};
    message.type = SCANNER_MSG_STATE;
    message.body.state = sampleState();
    EXPECT_LE(encode(message).size(), SCANNER_MAX_ENCODED);
}

TEST(Protocol, FullStateRoundTripsExactly)
{
    scanner_message message {};
    message.type = SCANNER_MSG_STATE;
    message.seq = 42;
    message.body.state = sampleState();

    const auto bytes = encode(message);
    ASSERT_GE(bytes.size(), 3U);
    EXPECT_EQ(bytes.front(), 0);
    EXPECT_EQ(bytes.back(), 0);
    for (std::size_t i = 1; i + 1 < bytes.size(); ++i)
        ASSERT_NE(bytes[i], 0);

    const auto messages = decodeAll(bytes);
    ASSERT_EQ(messages.size(), 1U);
    const scanner_message& decoded = messages.front();
    EXPECT_EQ(decoded.type, SCANNER_MSG_STATE);
    EXPECT_EQ(decoded.seq, 42);

    const scanner_state expected = sampleState();
    const scanner_state& state = decoded.body.state;
    EXPECT_EQ(state.time_us, expected.time_us);
    for (int i = 0; i < 4; ++i)
        EXPECT_EQ(state.quat[i], expected.quat[i]);
    for (int i = 0; i < 3; ++i) {
        EXPECT_EQ(state.position[i], expected.position[i]);
        EXPECT_EQ(state.velocity[i], expected.velocity[i]);
        EXPECT_EQ(state.accel_raw[i], expected.accel_raw[i]);
        EXPECT_EQ(state.gyro_raw[i], expected.gyro_raw[i]);
        EXPECT_EQ(state.mag_raw[i], expected.mag_raw[i]);
    }
    EXPECT_EQ(state.distance, expected.distance);
    EXPECT_EQ(state.temperature, expected.temperature);
    EXPECT_EQ(state.pressure, expected.pressure);
    EXPECT_EQ(state.baro_altitude, expected.baro_altitude);
    EXPECT_EQ(state.flags, expected.flags);
}

TEST(Protocol, CompactStateKeepsThePoseWithinItsResolution)
{
    scanner_message message {};
    message.type = SCANNER_MSG_STATE_COMPACT;
    message.body.state = sampleState();

    const auto bytes = encode(message);
    EXPECT_LE(bytes.size(), 35U); // ~27 frames/s fit in 9600 baud

    const auto messages = decodeAll(bytes);
    ASSERT_EQ(messages.size(), 1U);
    const scanner_state& state = messages.front().body.state;
    const scanner_state expected = sampleState();

    EXPECT_EQ(state.time_us, expected.time_us);
    for (int i = 0; i < 4; ++i)
        EXPECT_NEAR(state.quat[i], expected.quat[i], 1.0f / 32767.0f);
    for (int i = 0; i < 3; ++i)
        EXPECT_NEAR(state.position[i], expected.position[i], 0.0005f);
    EXPECT_NEAR(state.distance, expected.distance, 0.0005f);
    EXPECT_EQ(state.flags, expected.flags);
    EXPECT_TRUE(std::isnan(state.pressure)); // not carried
}

TEST(Protocol, CompactStateMarksAMissingEcho)
{
    scanner_message message {};
    message.type = SCANNER_MSG_STATE_COMPACT;
    message.body.state = sampleState();
    message.body.state.flags = SCANNER_FLAG_IMU_OK;
    message.body.state.distance = -1.0f;

    const auto messages = decodeAll(encode(message));
    ASSERT_EQ(messages.size(), 1U);
    EXPECT_EQ(messages.front().body.state.flags & SCANNER_FLAG_DISTANCE_VALID, 0U);
    EXPECT_LT(messages.front().body.state.distance, 0.0f);
}

TEST(Protocol, CommandsAndRepliesRoundTrip)
{
    scanner_message info {};
    info.type = SCANNER_MSG_INFO;
    info.body.info = { .protocol_version = 1, .firmware_major = 2, .firmware_minor = 3,
                       .link = SCANNER_LINK_RADIO, .sample_rate_hz = 200, .stream_rate_hz = 10,
                       .stream_kind = SCANNER_STREAM_COMPACT, .sensors = 7 };

    scanner_message ack {};
    ack.type = SCANNER_MSG_ACK;
    ack.body.ack = { .command = SCANNER_MSG_CMD_SET_STREAM, .seq = 9, .status = 1 };

    scanner_message magCal {};
    magCal.type = SCANNER_MSG_CMD_SET_MAG_CAL;
    magCal.body.mag_calibration = { .offset = { 1.5f, -2.5f, 3.0f },
                                    .scale = { 0.9f, 1.1f, 1.0f } };

    scanner_message stream {};
    stream.type = SCANNER_MSG_CMD_SET_STREAM;
    stream.body.stream = { .rate_hz = 25, .kind = SCANNER_STREAM_FULL };

    scanner_message gyro {};
    gyro.type = SCANNER_MSG_CMD_CALIBRATE_GYRO;
    gyro.body.gyro_calibration.samples = 400;

    scanner_message hello {};
    hello.type = SCANNER_MSG_CMD_HELLO;

    std::vector<std::uint8_t> bytes;
    for (const auto& message : { info, ack, magCal, stream, gyro, hello }) {
        const auto encoded = encode(message);
        ASSERT_FALSE(encoded.empty());
        bytes.insert(bytes.end(), encoded.begin(), encoded.end());
    }

    const auto messages = decodeAll(bytes);
    ASSERT_EQ(messages.size(), 6U);
    EXPECT_EQ(messages[0].body.info.stream_rate_hz, 10);
    EXPECT_EQ(messages[0].body.info.link, SCANNER_LINK_RADIO);
    EXPECT_EQ(messages[0].body.info.sensors, 7);
    EXPECT_EQ(messages[1].body.ack.seq, 9);
    EXPECT_EQ(messages[1].body.ack.status, 1);
    EXPECT_EQ(messages[2].body.mag_calibration.offset[1], -2.5f);
    EXPECT_EQ(messages[2].body.mag_calibration.scale[0], 0.9f);
    EXPECT_EQ(messages[3].body.stream.rate_hz, 25);
    EXPECT_EQ(messages[4].body.gyro_calibration.samples, 400);
    EXPECT_EQ(messages[5].type, SCANNER_MSG_CMD_HELLO);
}

TEST(Protocol, UnknownTypesAreNotEncoded)
{
    scanner_message message {};
    message.type = 0x7F;
    std::array<std::uint8_t, SCANNER_MAX_ENCODED> buffer {};
    EXPECT_EQ(scanner_encode(&message, buffer.data(), buffer.size()), 0U);
}

TEST(Decoder, ResynchronizesAfterGarbageAndCorruption)
{
    scanner_message message {};
    message.type = SCANNER_MSG_STATE;
    message.body.state = sampleState();
    const auto frame = encode(message);

    std::vector<std::uint8_t> stream { 'O', 'K', '\r', '\n' }; // e.g. ESP-01 chatter
    stream.insert(stream.end(), frame.begin(), frame.end());

    auto corrupted = frame;
    corrupted[10] = corrupted[10] == 0x55 ? 0x56 : 0x55; // CRC mismatch
    stream.insert(stream.end(), corrupted.begin(), corrupted.end());

    stream.insert(stream.end(), frame.begin(), frame.end());

    scanner_decoder decoder {};
    scanner_decoder_init(&decoder);
    const auto messages = decodeAll(stream, &decoder);
    EXPECT_EQ(messages.size(), 2U);
    EXPECT_EQ(decoder.frames, 2U);
    EXPECT_EQ(decoder.errors, 2U); // the garbage line and the corrupted frame
}

TEST(Decoder, DropsOverlongFramesAndRecovers)
{
    std::vector<std::uint8_t> stream(std::size_t { SCANNER_MAX_ENCODED } * 3U, 0x42);
    stream.push_back(0);

    scanner_message hello {};
    hello.type = SCANNER_MSG_CMD_HELLO;
    const auto frame = encode(hello);
    stream.insert(stream.end(), frame.begin(), frame.end());

    scanner_decoder decoder {};
    scanner_decoder_init(&decoder);
    const auto messages = decodeAll(stream, &decoder);
    ASSERT_EQ(messages.size(), 1U);
    EXPECT_EQ(messages.front().type, SCANNER_MSG_CMD_HELLO);
    EXPECT_EQ(decoder.errors, 1U);
}

TEST(Decoder, IgnoresRepeatedDelimiters)
{
    const std::array<std::uint8_t, 4> zeros {};
    scanner_decoder decoder {};
    scanner_decoder_init(&decoder);
    EXPECT_TRUE(decodeAll(zeros, &decoder).empty());
    EXPECT_EQ(decoder.errors, 0U);
}

TEST(Decoder, RejectsAFrameWithTheWrongPayloadSize)
{
    // A HELLO (no payload) with one extra byte and a valid CRC (no delimiters).
    std::array<std::uint8_t, 5> frame { SCANNER_MSG_CMD_HELLO, 0, 0x99, 0, 0 };
    const std::uint16_t crc = scanner_crc16(frame.data(), 3);
    frame[3] = static_cast<std::uint8_t>(crc & 0xFFU);
    frame[4] = static_cast<std::uint8_t>(crc >> 8U);

    std::array<std::uint8_t, 16> encoded {};
    const std::size_t length =
        scanner_cobs_encode(frame.data(), frame.size(), encoded.data(), encoded.size());
    scanner_message message {};
    EXPECT_FALSE(scanner_decode_frame(encoded.data(), length, &message));
}
