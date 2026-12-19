/*
 * Scanner wire protocol, shared by the firmware and the Visualizer.
 *
 * Every message is one frame:
 *
 *     COBS( type:u8 | seq:u8 | payload | crc16:u16 ) 0x00
 *
 * - All multi-byte fields are little-endian; floats are IEEE-754 binary32.
 * - crc16 is CRC-16/CCITT-FALSE (poly 0x1021, init 0xFFFF) over type, seq and
 *   payload.
 * - COBS removes every 0x00 from the frame, so 0x00 only ever marks the end of
 *   a frame: a receiver that joins mid-stream resynchronizes at the next 0x00.
 *
 * The same frames travel over every link (USB CDC, ESP-01 UDP, HC-12 radio).
 * Plain C99, no allocation, no platform headers.
 */
#ifndef SCANNER_PROTOCOL_H
#define SCANNER_PROTOCOL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define SCANNER_PROTOCOL_VERSION 1u

/* Largest payload of any message. */
#define SCANNER_MAX_PAYLOAD 96u
/* type + seq + payload + crc16 */
#define SCANNER_MAX_FRAME (SCANNER_MAX_PAYLOAD + 4u)
/* COBS adds one byte per 254 plus the leading code byte; a delimiter goes on
 * each side of the frame. */
#define SCANNER_MAX_ENCODED (SCANNER_MAX_FRAME + SCANNER_MAX_FRAME / 254u + 3u)

/* UDP port the ESP-01 broadcasts to and listens on. */
#define SCANNER_UDP_PORT 4210u

typedef enum scanner_msg_type {
    /* Device -> host */
    SCANNER_MSG_STATE = 0x01,         /* scanner_state, full precision */
    SCANNER_MSG_STATE_COMPACT = 0x02, /* scanner_state, pose only (radio) */
    SCANNER_MSG_INFO = 0x03,          /* scanner_info */
    SCANNER_MSG_ACK = 0x04,           /* scanner_ack */

    /* Host -> device */
    SCANNER_MSG_CMD_RESET_POSE = 0x10,     /* no payload */
    SCANNER_MSG_CMD_CALIBRATE_GYRO = 0x11, /* scanner_gyro_calibration */
    SCANNER_MSG_CMD_SET_MAG_CAL = 0x12,    /* scanner_mag_calibration */
    SCANNER_MSG_CMD_SET_STREAM = 0x13,     /* scanner_stream_config */
    SCANNER_MSG_CMD_HELLO = 0x14           /* no payload; answered by INFO */
} scanner_msg_type;

/* scanner_state.flags and scanner_info.sensors */
#define SCANNER_FLAG_IMU_OK 0x0001u           /* MPU6050 answering */
#define SCANNER_FLAG_MAG_OK 0x0002u           /* HMC5883L answering */
#define SCANNER_FLAG_BARO_OK 0x0004u          /* MS5611 answering, PROM CRC ok */
#define SCANNER_FLAG_DISTANCE_VALID 0x0008u   /* distance holds an echo */
#define SCANNER_FLAG_STATIONARY 0x0010u       /* zero-velocity update active */
#define SCANNER_FLAG_GYRO_CALIBRATING 0x0020u /* keep the device still */
#define SCANNER_FLAG_MAG_CALIBRATED 0x0040u   /* a mag calibration is applied */
#define SCANNER_FLAG_SIMULATED 0x0080u        /* produced by the host simulator */

typedef enum scanner_link {
    SCANNER_LINK_USB = 0,
    SCANNER_LINK_WIFI = 1,
    SCANNER_LINK_RADIO = 2,
    SCANNER_LINK_SIMULATOR = 3
} scanner_link;

typedef enum scanner_stream_kind {
    SCANNER_STREAM_FULL = 0,   /* SCANNER_MSG_STATE */
    SCANNER_STREAM_COMPACT = 1 /* SCANNER_MSG_STATE_COMPACT */
} scanner_stream_kind;

typedef enum scanner_ack_status {
    SCANNER_ACK_OK = 0,
    SCANNER_ACK_BAD_ARGUMENT = 1,
    SCANNER_ACK_BUSY = 2,
    SCANNER_ACK_UNSUPPORTED = 3
} scanner_ack_status;

/*
 * The device's estimate and its sensors.
 *
 * World frame: x = magnetic north, y = west, z = up, origin where the pose was
 * last reset. quat (w, x, y, z) rotates body vectors into the world frame.
 * Body frame: the MPU6050's axes as printed on the GY-86.
 */
typedef struct scanner_state {
    uint32_t time_us;     /* device clock, wraps after ~71 minutes */
    float quat[4];        /* w, x, y, z */
    float position[3];    /* m */
    float velocity[3];    /* m/s */
    float distance;       /* m, along body +X; valid with FLAG_DISTANCE_VALID */
    int16_t accel_raw[3]; /* MPU6050 counts (+-4 g: 8192 LSB/g) */
    int16_t gyro_raw[3];  /* MPU6050 counts (+-500 dps: 65.5 LSB/dps) */
    int16_t mag_raw[3];   /* HMC5883L counts in its own X, Y, Z order */
    float temperature;    /* degrees C (MPU6050) */
    float pressure;       /* Pa (MS5611) */
    float baro_altitude;  /* m above the pressure at the last pose reset */
    uint16_t flags;       /* SCANNER_FLAG_* */
} scanner_state;

typedef struct scanner_info {
    uint8_t protocol_version;
    uint8_t firmware_major;
    uint8_t firmware_minor;
    uint8_t link;           /* scanner_link the INFO was sent on */
    uint16_t sample_rate_hz; /* IMU / fusion rate */
    uint16_t stream_rate_hz; /* state messages per second on this link */
    uint8_t stream_kind;    /* scanner_stream_kind */
    uint16_t sensors;       /* SCANNER_FLAG_IMU_OK | MAG_OK | BARO_OK */
} scanner_info;

typedef struct scanner_ack {
    uint8_t command; /* scanner_msg_type acknowledged */
    uint8_t seq;     /* its sequence number */
    uint8_t status;  /* scanner_ack_status */
} scanner_ack;

typedef struct scanner_gyro_calibration {
    uint16_t samples; /* averaged while the device is still; 0 = default */
} scanner_gyro_calibration;

/* corrected = (raw - offset) * scale, per HMC5883L axis (raw counts). */
typedef struct scanner_mag_calibration {
    float offset[3];
    float scale[3];
} scanner_mag_calibration;

typedef struct scanner_stream_config {
    uint16_t rate_hz; /* 1..200 */
    uint8_t kind;     /* scanner_stream_kind */
} scanner_stream_config;

typedef struct scanner_message {
    uint8_t type; /* scanner_msg_type */
    uint8_t seq;
    union {
        scanner_state state; /* STATE and STATE_COMPACT */
        scanner_info info;
        scanner_ack ack;
        scanner_gyro_calibration gyro_calibration;
        scanner_mag_calibration mag_calibration;
        scanner_stream_config stream;
    } body;
} scanner_message;

/* ---- Messages --------------------------------------------------------------- */

/* Payload size of a message type, or -1 for an unknown type. */
int scanner_payload_size(uint8_t type);

/*
 * Encodes msg into out as a complete frame: 0x00, COBS data, 0x00. Returns the
 * number of bytes written, or 0 if the type is unknown or out is too small
 * (SCANNER_MAX_ENCODED is always enough).
 *
 * A compact state keeps: time, quaternion (1/32767), position (mm, int32),
 * distance (mm, uint16; 0xFFFF when invalid) and flags.
 */
size_t scanner_encode(const scanner_message* msg, uint8_t* out, size_t out_size);

/*
 * Decodes one COBS-encoded frame, without its 0x00 delimiter. Returns false on
 * a COBS error, a CRC mismatch, an unknown type or a wrong payload size.
 */
bool scanner_decode_frame(const uint8_t* encoded, size_t length, scanner_message* msg);

/* ---- Stream decoder ------------------------------------------------------------ */

typedef struct scanner_decoder {
    uint8_t buffer[SCANNER_MAX_ENCODED];
    size_t length;
    bool overflow;      /* discarding bytes until the next delimiter */
    uint32_t frames;    /* valid messages decoded */
    uint32_t errors;    /* frames dropped: bad COBS, CRC, type, size, too long */
} scanner_decoder;

void scanner_decoder_init(scanner_decoder* decoder);

/* Feeds one received byte. Returns true when it completed a valid message. */
bool scanner_decoder_push(scanner_decoder* decoder, uint8_t byte, scanner_message* msg);

/* ---- Building blocks ------------------------------------------------------------ */

uint16_t scanner_crc16(const uint8_t* data, size_t length);

/* Returns the encoded length (no delimiter), or 0 if out is too small. */
size_t scanner_cobs_encode(const uint8_t* data, size_t length, uint8_t* out, size_t out_size);

/* Returns the decoded length, or (size_t)-1 on malformed input or overflow. */
size_t scanner_cobs_decode(const uint8_t* data, size_t length, uint8_t* out, size_t out_size);

#ifdef __cplusplus
}
#endif

#endif /* SCANNER_PROTOCOL_H */
