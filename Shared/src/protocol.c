#include "scanner/protocol.h"

#include <math.h>
#include <string.h>

/* ---- Little-endian packing --------------------------------------------------- */

typedef struct writer {
    uint8_t* data;
    size_t length;
} writer;

typedef struct reader {
    const uint8_t* data;
    size_t position;
} reader;

static void put_u8(writer* w, uint8_t value)
{
    w->data[w->length++] = value;
}

static void put_u16(writer* w, uint16_t value)
{
    put_u8(w, (uint8_t)(value & 0xFFu));
    put_u8(w, (uint8_t)(value >> 8));
}

static void put_u32(writer* w, uint32_t value)
{
    put_u16(w, (uint16_t)(value & 0xFFFFu));
    put_u16(w, (uint16_t)(value >> 16));
}

static void put_i16(writer* w, int16_t value)
{
    put_u16(w, (uint16_t)value);
}

static void put_i32(writer* w, int32_t value)
{
    put_u32(w, (uint32_t)value);
}

static void put_f32(writer* w, float value)
{
    uint32_t bits;
    memcpy(&bits, &value, sizeof bits);
    put_u32(w, bits);
}

static uint8_t get_u8(reader* r)
{
    return r->data[r->position++];
}

static uint16_t get_u16(reader* r)
{
    const uint16_t low = get_u8(r);
    const uint16_t high = get_u8(r);
    return (uint16_t)(low | (uint16_t)(high << 8));
}

static uint32_t get_u32(reader* r)
{
    const uint32_t low = get_u16(r);
    const uint32_t high = get_u16(r);
    return low | (high << 16);
}

static int16_t get_i16(reader* r)
{
    return (int16_t)get_u16(r);
}

static int32_t get_i32(reader* r)
{
    return (int32_t)get_u32(r);
}

static float get_f32(reader* r)
{
    const uint32_t bits = get_u32(r);
    float value;
    memcpy(&value, &bits, sizeof value);
    return value;
}

/* Rounds and saturates to the int32 range (NaN becomes 0). */
static int32_t to_i32(float value)
{
    if (!(value == value))
        return 0;
    if (value >= 2147483520.0f)
        return INT32_MAX;
    if (value <= -2147483520.0f)
        return INT32_MIN;
    return (int32_t)lroundf(value);
}

static int16_t to_i16(float value)
{
    const int32_t rounded = to_i32(value);
    if (rounded > INT16_MAX)
        return INT16_MAX;
    if (rounded < INT16_MIN)
        return INT16_MIN;
    return (int16_t)rounded;
}

/* ---- Payloads ---------------------------------------------------------------- */

#define STATE_SIZE 80
#define STATE_COMPACT_SIZE 28
#define INFO_SIZE 11
#define ACK_SIZE 3
#define GYRO_CALIBRATION_SIZE 2
#define MAG_CALIBRATION_SIZE 24
#define STREAM_SIZE 3

#define COMPACT_DISTANCE_INVALID 0xFFFFu

int scanner_payload_size(uint8_t type)
{
    switch (type) {
    case SCANNER_MSG_STATE:
        return STATE_SIZE;
    case SCANNER_MSG_STATE_COMPACT:
        return STATE_COMPACT_SIZE;
    case SCANNER_MSG_INFO:
        return INFO_SIZE;
    case SCANNER_MSG_ACK:
        return ACK_SIZE;
    case SCANNER_MSG_CMD_RESET_POSE:
    case SCANNER_MSG_CMD_HELLO:
        return 0;
    case SCANNER_MSG_CMD_CALIBRATE_GYRO:
        return GYRO_CALIBRATION_SIZE;
    case SCANNER_MSG_CMD_SET_MAG_CAL:
        return MAG_CALIBRATION_SIZE;
    case SCANNER_MSG_CMD_SET_STREAM:
        return STREAM_SIZE;
    default:
        return -1;
    }
}

static void write_state(writer* w, const scanner_state* s)
{
    put_u32(w, s->time_us);
    for (int i = 0; i < 4; ++i)
        put_f32(w, s->quat[i]);
    for (int i = 0; i < 3; ++i)
        put_f32(w, s->position[i]);
    for (int i = 0; i < 3; ++i)
        put_f32(w, s->velocity[i]);
    put_f32(w, s->distance);
    for (int i = 0; i < 3; ++i)
        put_i16(w, s->accel_raw[i]);
    for (int i = 0; i < 3; ++i)
        put_i16(w, s->gyro_raw[i]);
    for (int i = 0; i < 3; ++i)
        put_i16(w, s->mag_raw[i]);
    put_f32(w, s->temperature);
    put_f32(w, s->pressure);
    put_f32(w, s->baro_altitude);
    put_u16(w, s->flags);
}

static void read_state(reader* r, scanner_state* s)
{
    s->time_us = get_u32(r);
    for (int i = 0; i < 4; ++i)
        s->quat[i] = get_f32(r);
    for (int i = 0; i < 3; ++i)
        s->position[i] = get_f32(r);
    for (int i = 0; i < 3; ++i)
        s->velocity[i] = get_f32(r);
    s->distance = get_f32(r);
    for (int i = 0; i < 3; ++i)
        s->accel_raw[i] = get_i16(r);
    for (int i = 0; i < 3; ++i)
        s->gyro_raw[i] = get_i16(r);
    for (int i = 0; i < 3; ++i)
        s->mag_raw[i] = get_i16(r);
    s->temperature = get_f32(r);
    s->pressure = get_f32(r);
    s->baro_altitude = get_f32(r);
    s->flags = get_u16(r);
}

static void write_state_compact(writer* w, const scanner_state* s)
{
    put_u32(w, s->time_us);
    for (int i = 0; i < 4; ++i)
        put_i16(w, to_i16(s->quat[i] * 32767.0f));
    for (int i = 0; i < 3; ++i)
        put_i32(w, to_i32(s->position[i] * 1000.0f));

    uint16_t distance_mm = COMPACT_DISTANCE_INVALID;
    if ((s->flags & SCANNER_FLAG_DISTANCE_VALID) != 0u && s->distance >= 0.0f) {
        const float mm = s->distance * 1000.0f;
        distance_mm = mm >= 65534.0f ? 65534u : (uint16_t)lroundf(mm);
    }
    put_u16(w, distance_mm);
    put_u16(w, s->flags);
}

static void read_state_compact(reader* r, scanner_state* s)
{
    memset(s, 0, sizeof *s);
    s->time_us = get_u32(r);
    for (int i = 0; i < 4; ++i)
        s->quat[i] = (float)get_i16(r) / 32767.0f;
    for (int i = 0; i < 3; ++i)
        s->position[i] = (float)get_i32(r) / 1000.0f;

    const uint16_t distance_mm = get_u16(r);
    s->flags = get_u16(r);
    if (distance_mm == COMPACT_DISTANCE_INVALID) {
        s->distance = -1.0f;
        s->flags &= (uint16_t)~SCANNER_FLAG_DISTANCE_VALID;
    } else {
        s->distance = (float)distance_mm / 1000.0f;
    }
    s->pressure = NAN;
    s->temperature = NAN;
    s->baro_altitude = NAN;
}

static void write_payload(writer* w, const scanner_message* msg)
{
    switch (msg->type) {
    case SCANNER_MSG_STATE:
        write_state(w, &msg->body.state);
        break;
    case SCANNER_MSG_STATE_COMPACT:
        write_state_compact(w, &msg->body.state);
        break;
    case SCANNER_MSG_INFO: {
        const scanner_info* info = &msg->body.info;
        put_u8(w, info->protocol_version);
        put_u8(w, info->firmware_major);
        put_u8(w, info->firmware_minor);
        put_u8(w, info->link);
        put_u16(w, info->sample_rate_hz);
        put_u16(w, info->stream_rate_hz);
        put_u8(w, info->stream_kind);
        put_u16(w, info->sensors);
        break;
    }
    case SCANNER_MSG_ACK:
        put_u8(w, msg->body.ack.command);
        put_u8(w, msg->body.ack.seq);
        put_u8(w, msg->body.ack.status);
        break;
    case SCANNER_MSG_CMD_CALIBRATE_GYRO:
        put_u16(w, msg->body.gyro_calibration.samples);
        break;
    case SCANNER_MSG_CMD_SET_MAG_CAL:
        for (int i = 0; i < 3; ++i)
            put_f32(w, msg->body.mag_calibration.offset[i]);
        for (int i = 0; i < 3; ++i)
            put_f32(w, msg->body.mag_calibration.scale[i]);
        break;
    case SCANNER_MSG_CMD_SET_STREAM:
        put_u16(w, msg->body.stream.rate_hz);
        put_u8(w, msg->body.stream.kind);
        break;
    default: /* no payload */
        break;
    }
}

static void read_payload(reader* r, scanner_message* msg)
{
    switch (msg->type) {
    case SCANNER_MSG_STATE:
        read_state(r, &msg->body.state);
        break;
    case SCANNER_MSG_STATE_COMPACT:
        read_state_compact(r, &msg->body.state);
        break;
    case SCANNER_MSG_INFO: {
        scanner_info* info = &msg->body.info;
        info->protocol_version = get_u8(r);
        info->firmware_major = get_u8(r);
        info->firmware_minor = get_u8(r);
        info->link = get_u8(r);
        info->sample_rate_hz = get_u16(r);
        info->stream_rate_hz = get_u16(r);
        info->stream_kind = get_u8(r);
        info->sensors = get_u16(r);
        break;
    }
    case SCANNER_MSG_ACK:
        msg->body.ack.command = get_u8(r);
        msg->body.ack.seq = get_u8(r);
        msg->body.ack.status = get_u8(r);
        break;
    case SCANNER_MSG_CMD_CALIBRATE_GYRO:
        msg->body.gyro_calibration.samples = get_u16(r);
        break;
    case SCANNER_MSG_CMD_SET_MAG_CAL:
        for (int i = 0; i < 3; ++i)
            msg->body.mag_calibration.offset[i] = get_f32(r);
        for (int i = 0; i < 3; ++i)
            msg->body.mag_calibration.scale[i] = get_f32(r);
        break;
    case SCANNER_MSG_CMD_SET_STREAM:
        msg->body.stream.rate_hz = get_u16(r);
        msg->body.stream.kind = get_u8(r);
        break;
    default:
        break;
    }
}

/* ---- CRC and COBS --------------------------------------------------------------- */

uint16_t scanner_crc16(const uint8_t* data, size_t length)
{
    uint16_t crc = 0xFFFFu;
    for (size_t i = 0; i < length; ++i) {
        crc ^= (uint16_t)((uint16_t)data[i] << 8);
        for (int bit = 0; bit < 8; ++bit)
            crc = (crc & 0x8000u) != 0u ? (uint16_t)(((uint32_t)crc << 1) ^ 0x1021u)
                                        : (uint16_t)((uint32_t)crc << 1);
    }
    return crc;
}

size_t scanner_cobs_encode(const uint8_t* data, size_t length, uint8_t* out, size_t out_size)
{
    if (out_size == 0u)
        return 0u;

    size_t code_index = 0;
    size_t write = 1;
    uint8_t code = 1;

    for (size_t i = 0; i < length; ++i) {
        if (data[i] == 0u) {
            out[code_index] = code;
            code = 1;
            code_index = write++;
            if (code_index >= out_size)
                return 0u;
        } else {
            if (write >= out_size)
                return 0u;
            out[write++] = data[i];
            ++code;
            if (code == 0xFFu) {
                out[code_index] = code;
                code = 1;
                code_index = write++;
                if (code_index >= out_size && i + 1u < length)
                    return 0u;
            }
        }
    }

    if (code_index >= out_size)
        return 0u;
    out[code_index] = code;
    return write;
}

size_t scanner_cobs_decode(const uint8_t* data, size_t length, uint8_t* out, size_t out_size)
{
    const size_t error = (size_t)-1;
    size_t read = 0;
    size_t write = 0;

    while (read < length) {
        const uint8_t code = data[read++];
        if (code == 0u)
            return error;

        for (uint8_t i = 1; i < code; ++i) {
            if (read >= length || data[read] == 0u || write >= out_size)
                return error;
            out[write++] = data[read++];
        }

        if (code != 0xFFu && read < length) {
            if (write >= out_size)
                return error;
            out[write++] = 0u;
        }
    }

    return write;
}

/* ---- Frames ---------------------------------------------------------------------- */

size_t scanner_encode(const scanner_message* msg, uint8_t* out, size_t out_size)
{
    const int payload = scanner_payload_size(msg->type);
    if (payload < 0)
        return 0u;

    uint8_t frame[SCANNER_MAX_FRAME];
    writer w = { frame, 0 };
    put_u8(&w, msg->type);
    put_u8(&w, msg->seq);
    write_payload(&w, msg);
    put_u16(&w, scanner_crc16(frame, w.length));

    /* A delimiter on both sides: a frame that follows noise (radio) or text
     * (ESP-01 replies) still starts cleanly. Empty frames are ignored. */
    if (out_size < 2u)
        return 0u;
    out[0] = 0u;
    const size_t encoded = scanner_cobs_encode(frame, w.length, out + 1, out_size - 2u);
    if (encoded == 0u)
        return 0u;
    out[encoded + 1u] = 0u;
    return encoded + 2u;
}

bool scanner_decode_frame(const uint8_t* encoded, size_t length, scanner_message* msg)
{
    uint8_t frame[SCANNER_MAX_FRAME];
    const size_t size = scanner_cobs_decode(encoded, length, frame, sizeof frame);
    if (size == (size_t)-1 || size < 4u)
        return false;

    const uint16_t expected = (uint16_t)(frame[size - 2u] | (uint16_t)(frame[size - 1u] << 8));
    if (scanner_crc16(frame, size - 2u) != expected)
        return false;

    const int payload = scanner_payload_size(frame[0]);
    if (payload < 0 || (size_t)payload != size - 4u)
        return false;

    memset(msg, 0, sizeof *msg);
    msg->type = frame[0];
    msg->seq = frame[1];
    reader r = { frame + 2, 0 };
    read_payload(&r, msg);
    return true;
}

void scanner_decoder_init(scanner_decoder* decoder)
{
    memset(decoder, 0, sizeof *decoder);
}

bool scanner_decoder_push(scanner_decoder* decoder, uint8_t byte, scanner_message* msg)
{
    if (byte != 0u) {
        if (decoder->overflow)
            return false;
        if (decoder->length >= sizeof decoder->buffer) {
            decoder->overflow = true;
            decoder->length = 0;
            ++decoder->errors;
            return false;
        }
        decoder->buffer[decoder->length++] = byte;
        return false;
    }

    /* Delimiter: end of a frame. Empty frames (repeated delimiters) are ignored. */
    const size_t length = decoder->length;
    const bool overflow = decoder->overflow;
    decoder->length = 0;
    decoder->overflow = false;

    if (overflow || length == 0u)
        return false;

    if (!scanner_decode_frame(decoder->buffer, length, msg)) {
        ++decoder->errors;
        return false;
    }

    ++decoder->frames;
    return true;
}
