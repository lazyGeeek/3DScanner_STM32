#include "app.h"

#include "app_config.h"
#include "esp01.h"
#include "gy86.h"
#include "serial_port.h"
#include "sonar.h"
#include "timebase.h"
#include "usb_link.h"

#include <scanner/navigation.h>
#include <scanner/protocol.h>
#include <scanner/sensors.h>

#include <math.h>
#include <string.h>

/* ---- Links ---------------------------------------------------------------------- */

typedef struct app_link {
    scanner_link kind;
    bool (*connected)(void);
    bool (*write)(const uint8_t* data, size_t length);
    bool (*read)(uint8_t* byte);
    uint32_t bytes_per_second; /* what the link carries, for SET_STREAM checks */

    scanner_decoder decoder;
    uint16_t rate_hz;
    uint8_t stream_kind;
    uint64_t next_state_us;
    uint8_t seq;
    bool was_connected;
    uint32_t dropped; /* states not queued: the link was full */
} app_link;

static serial_port wifi_port;
static serial_port radio_port;

static bool radio_connected(void)
{
    return true; /* a radio can't tell whether anyone listens */
}

static bool radio_write(const uint8_t* data, size_t length)
{
    return serial_write(&radio_port, data, length);
}

static bool radio_read(uint8_t* byte)
{
    return serial_read(&radio_port, byte);
}

enum { LINK_USB, LINK_WIFI, LINK_RADIO, LINK_COUNT };

static app_link links[LINK_COUNT] = {
    [LINK_USB] = { .kind = SCANNER_LINK_USB,
                   .connected = usb_link_connected,
                   .write = usb_link_write,
                   .read = usb_link_read,
                   .bytes_per_second = 500000u,
                   .rate_hz = APP_USB_RATE_HZ,
                   .stream_kind = SCANNER_STREAM_FULL },
    [LINK_WIFI] = { .kind = SCANNER_LINK_WIFI,
                    .connected = esp01_ready,
                    .write = esp01_write,
                    .read = esp01_read,
                    .bytes_per_second = 8000u, /* AT+CIPSEND round trips limit it */
                    .rate_hz = APP_WIFI_RATE_HZ,
                    .stream_kind = SCANNER_STREAM_FULL },
    [LINK_RADIO] = { .kind = SCANNER_LINK_RADIO,
                     .connected = radio_connected,
                     .write = radio_write,
                     .read = radio_read,
                     .bytes_per_second = APP_RADIO_BAUD / 10u * 9u / 10u, /* 90 % of 8N1 */
                     .rate_hz = APP_RADIO_RATE_HZ,
                     .stream_kind = SCANNER_STREAM_COMPACT },
};

/* ---- State ------------------------------------------------------------------------ */

static gy86 sensors;
static scanner_nav nav;
static scanner_mag_correction mag_correction;
static bool mag_calibrated;
static const scanner_axis_map mag_axis_map = APP_MAG_AXIS_MAP;

static scanner_state current; /* raw readings, pose, flags */
static uint64_t last_imu_us;
static bool have_imu_sample;
static uint32_t imu_samples;
static float temperature_c = 20.0f;
static float distance_m = -1.0f;

#define GYRO_CALIBRATION_SAMPLES 400u /* 2 s at 200 Hz */
#define MAG_EVERY 3u                  /* HMC5883L at 75 Hz: read every third sample */
#define LED_PORT GPIOC
#define LED_PIN GPIO_PIN_13           /* BlackPill LED, active low */

/* ---- Sending -------------------------------------------------------------------------- */

static void send(app_link* link, scanner_message* message)
{
    uint8_t buffer[SCANNER_MAX_ENCODED];
    message->seq = link->seq++;
    const size_t length = scanner_encode(message, buffer, sizeof buffer);
    if (length == 0u || !link->write(buffer, length))
        ++link->dropped;
}

static uint16_t sensor_flags(void)
{
    uint16_t flags = 0u;
    if (sensors.imu_ok)
        flags |= SCANNER_FLAG_IMU_OK;
    if (sensors.mag_ok)
        flags |= SCANNER_FLAG_MAG_OK;
    if (sensors.baro_ok)
        flags |= SCANNER_FLAG_BARO_OK;
    return flags;
}

static void send_info(app_link* link)
{
    scanner_message message;
    memset(&message, 0, sizeof message);
    message.type = SCANNER_MSG_INFO;
    message.body.info.protocol_version = SCANNER_PROTOCOL_VERSION;
    message.body.info.firmware_major = APP_FIRMWARE_MAJOR;
    message.body.info.firmware_minor = APP_FIRMWARE_MINOR;
    message.body.info.link = (uint8_t)link->kind;
    message.body.info.sample_rate_hz = APP_SAMPLE_RATE_HZ;
    message.body.info.stream_rate_hz = link->rate_hz;
    message.body.info.stream_kind = link->stream_kind;
    message.body.info.sensors = sensor_flags();
    send(link, &message);
}

static void send_ack(app_link* link, uint8_t command, uint8_t seq, scanner_ack_status status)
{
    scanner_message message;
    memset(&message, 0, sizeof message);
    message.type = SCANNER_MSG_ACK;
    message.body.ack.command = command;
    message.body.ack.seq = seq;
    message.body.ack.status = (uint8_t)status;
    send(link, &message);
}

static void send_state(app_link* link)
{
    scanner_message message;
    memset(&message, 0, sizeof message);
    message.type = link->stream_kind == SCANNER_STREAM_COMPACT ? SCANNER_MSG_STATE_COMPACT
                                                                : SCANNER_MSG_STATE;
    message.body.state = current;
    send(link, &message);
}

/* ---- Commands ----------------------------------------------------------------------- */

static bool valid_mag_calibration(const scanner_mag_calibration* calibration)
{
    for (int i = 0; i < 3; ++i)
        if (!isfinite(calibration->offset[i]) || !isfinite(calibration->scale[i]) ||
            !(calibration->scale[i] > 0.0f))
            return false;
    return true;
}

static void handle(app_link* link, const scanner_message* message)
{
    switch (message->type) {
    case SCANNER_MSG_CMD_HELLO:
        send_info(link);
        break;

    case SCANNER_MSG_CMD_RESET_POSE:
        scanner_nav_reset_pose(&nav);
        send_ack(link, message->type, message->seq, SCANNER_ACK_OK);
        break;

    case SCANNER_MSG_CMD_CALIBRATE_GYRO: {
        const uint16_t samples = message->body.gyro_calibration.samples;
        scanner_nav_calibrate_gyro(&nav, samples > 0u ? samples : GYRO_CALIBRATION_SAMPLES);
        send_ack(link, message->type, message->seq,
                 sensors.imu_ok ? SCANNER_ACK_OK : SCANNER_ACK_BUSY);
        break;
    }

    case SCANNER_MSG_CMD_SET_MAG_CAL: {
        const scanner_mag_calibration* calibration = &message->body.mag_calibration;
        const bool valid = valid_mag_calibration(calibration);
        if (valid) {
            memcpy(mag_correction.offset, calibration->offset, sizeof mag_correction.offset);
            memcpy(mag_correction.scale, calibration->scale, sizeof mag_correction.scale);
            /* Identity means "none". */
            mag_calibrated = false;
            for (int i = 0; i < 3; ++i)
                mag_calibrated = mag_calibrated || calibration->offset[i] != 0.0f ||
                                 calibration->scale[i] != 1.0f;
        }
        send_ack(link, message->type, message->seq,
                 valid ? SCANNER_ACK_OK : SCANNER_ACK_BAD_ARGUMENT);
        break;
    }

    case SCANNER_MSG_CMD_SET_STREAM: {
        const uint16_t rate = message->body.stream.rate_hz;
        const uint8_t kind = message->body.stream.kind;
        const int payload = scanner_payload_size(kind == SCANNER_STREAM_COMPACT
                                                     ? SCANNER_MSG_STATE_COMPACT
                                                     : SCANNER_MSG_STATE);
        const uint32_t frame = (uint32_t)payload + 7u; /* header, CRC, COBS, delimiters */
        const bool valid = rate >= 1u && rate <= APP_SAMPLE_RATE_HZ &&
                           (kind == SCANNER_STREAM_FULL || kind == SCANNER_STREAM_COMPACT) &&
                           (uint32_t)rate * frame <= link->bytes_per_second;
        if (valid) {
            link->rate_hz = rate;
            link->stream_kind = kind;
        }
        send_ack(link, message->type, message->seq,
                 valid ? SCANNER_ACK_OK : SCANNER_ACK_BAD_ARGUMENT);
        if (valid)
            send_info(link);
        break;
    }

    default:
        break; /* replies from another device, or unknown: ignored */
    }
}

/* ---- Sensors ------------------------------------------------------------------------ */

static void update_imu(uint64_t now_us)
{
    if (!gy86_imu_ready(&sensors))
        return;
    gy86_imu_sample sample;
    if (!gy86_read_imu(&sensors, &sample))
        return;

    memcpy(current.accel_raw, sample.accel, sizeof current.accel_raw);
    memcpy(current.gyro_raw, sample.gyro, sizeof current.gyro_raw);
    temperature_c = scanner_mpu6050_temperature(sample.temperature);

    if (imu_samples++ % MAG_EVERY == 0u) {
        int16_t mag[3];
        if (gy86_read_mag(&sensors, mag))
            memcpy(current.mag_raw, mag, sizeof current.mag_raw);
    }

    /* The sample's own clock: 1/200 s, but measured, as the MPU's oscillator
     * is only good to a few percent. */
    float dt = 1.0f / (float)APP_SAMPLE_RATE_HZ;
    if (have_imu_sample) {
        dt = (float)(now_us - last_imu_us) * 1e-6f;
        if (dt > 0.05f) /* a pause (re-initialisation): don't integrate across it */
            dt = 1.0f / (float)APP_SAMPLE_RATE_HZ;
    }
    last_imu_us = now_us;
    have_imu_sample = true;

    float accel[3];
    float gyro[3];
    scanner_accel_to_si(sample.accel, accel);
    scanner_gyro_to_si(sample.gyro, gyro);

    float mag_si[3];
    const float* mag_in = NULL;
    if (sensors.mag_ok) {
        const float raw[3] = { (float)current.mag_raw[0], (float)current.mag_raw[1],
                               (float)current.mag_raw[2] };
        float corrected[3];
        scanner_mag_correction_apply(&mag_correction, raw, corrected);
        scanner_axis_map_apply(&mag_axis_map, corrected, mag_si);
        mag_in = mag_si;
    }

    scanner_nav_update(&nav, accel, gyro, mag_in, dt);
}

static void update_state(uint64_t now_us)
{
    current.time_us = (uint32_t)now_us;
    memcpy(current.quat, nav.ahrs.q, sizeof current.quat);
    memcpy(current.position, nav.position, sizeof current.position);
    memcpy(current.velocity, nav.velocity, sizeof current.velocity);
    current.distance = distance_m;
    current.temperature = temperature_c;
    current.baro_altitude = nav.baro_valid ? nav.baro_altitude : NAN;

    uint16_t flags = sensor_flags();
    if (distance_m >= 0.0f)
        flags |= SCANNER_FLAG_DISTANCE_VALID;
    if (nav.stationary)
        flags |= SCANNER_FLAG_STATIONARY;
    if (scanner_nav_is_calibrating(&nav))
        flags |= SCANNER_FLAG_GYRO_CALIBRATING;
    if (mag_calibrated)
        flags |= SCANNER_FLAG_MAG_CALIBRATED;
    current.flags = flags;
}

static void update_led(uint32_t now_ms)
{
    uint32_t period = 1000u; /* running */
    if (!sensors.imu_ok)
        period = 200u;       /* no IMU: fast */
    else if (scanner_nav_is_calibrating(&nav))
        period = 100u;       /* keep still */
    const bool on = (now_ms % period) < period / 2u;
    HAL_GPIO_WritePin(LED_PORT, LED_PIN, on ? GPIO_PIN_RESET : GPIO_PIN_SET);
}

/* ---- Main loop ---------------------------------------------------------------------- */

void app_init(const app_peripherals* peripherals)
{
    timebase_init();
    usb_link_init();
    serial_init(&wifi_port, peripherals->wifi);
    serial_init(&radio_port, peripherals->radio);
    if (peripherals->radio->Init.BaudRate != APP_RADIO_BAUD)
        serial_set_baud(&radio_port, APP_RADIO_BAUD);
    esp01_init(&wifi_port);
    sonar_init(peripherals->timer);

    scanner_mag_correction_identity(&mag_correction);
    mag_calibrated = false;
    memset(&current, 0, sizeof current);
    current.pressure = NAN;
    current.baro_altitude = NAN;

    /* Sensors that don't answer now are retried in the loop. Navigation starts
     * with a gyro calibration: keep the device still for 2 s after power-up. */
    gy86_init(&sensors, peripherals->i2c);
    scanner_nav_config config;
    scanner_nav_default_config(&config);
    config.startup_gyro_samples = GYRO_CALIBRATION_SAMPLES;
    scanner_nav_init(&nav, &config);

    for (size_t i = 0; i < LINK_COUNT; ++i)
        scanner_decoder_init(&links[i].decoder);
}

void app_poll(void)
{
    const uint64_t now_us = timebase_us();
    const uint32_t now_ms = timebase_ms();

    /* Sensors */
    const bool had_imu = sensors.imu_ok;
    gy86_maintain(&sensors, now_ms);
    if (sensors.imu_ok && !had_imu)
        have_imu_sample = false; /* back: restart dt */
    update_imu(now_us);

    int32_t pressure = 0;
    int32_t temperature = 0;
    if (gy86_poll_baro(&sensors, now_ms, &pressure, &temperature)) {
        current.pressure = (float)pressure;
        scanner_nav_update_baro(&nav, (float)pressure);
    }

    sonar_poll(now_ms);
    float distance = 0.0f;
    if (sonar_take(temperature_c, &distance))
        distance_m = distance;

    update_state(now_us);

    /* Links */
    usb_link_poll();
    serial_poll(&radio_port);
    esp01_poll(now_ms);

    for (size_t i = 0; i < LINK_COUNT; ++i) {
        app_link* link = &links[i];

        uint8_t byte = 0u;
        scanner_message message;
        while (link->read(&byte))
            if (scanner_decoder_push(&link->decoder, byte, &message))
                handle(link, &message);

        const bool connected = link->connected();
        if (connected && !link->was_connected) {
            send_info(link);
            link->next_state_us = now_us;
        }
        link->was_connected = connected;

        if (connected && now_us >= link->next_state_us) {
            send_state(link);
            link->next_state_us += 1000000u / link->rate_hz;
            if (link->next_state_us < now_us) /* fell behind: don't burst */
                link->next_state_us = now_us + 1000000u / link->rate_hz;
        }
    }

    update_led(now_ms);
}

/* ---- HAL callbacks ------------------------------------------------------------------- */

static serial_port* port_for(const UART_HandleTypeDef* uart)
{
    if (uart == wifi_port.uart)
        return &wifi_port;
    if (uart == radio_port.uart)
        return &radio_port;
    return NULL;
}

void HAL_UART_RxCpltCallback(UART_HandleTypeDef* uart)
{
    serial_port* port = port_for(uart);
    if (port != NULL)
        serial_on_rx(port);
}

void HAL_UART_TxCpltCallback(UART_HandleTypeDef* uart)
{
    serial_port* port = port_for(uart);
    if (port != NULL)
        serial_on_tx(port);
}

void HAL_UART_ErrorCallback(UART_HandleTypeDef* uart)
{
    serial_port* port = port_for(uart);
    if (port != NULL)
        serial_on_error(port);
}

void HAL_GPIO_EXTI_Callback(uint16_t pin)
{
    if (pin == GPIO_PIN_1)
        sonar_on_echo_edge();
}
