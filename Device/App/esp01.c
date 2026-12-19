#include "esp01.h"

#include "app_config.h"
#include "ring_buffer.h"

#include <stdio.h>
#include <string.h>

#define STR_(x) #x
#define STR(x) STR_(x)

#define LINE_SIZE 96u
#define DATAGRAM_MAX 1024u /* per AT+CIPSEND (the AT firmware allows 2048) */
#define BATCH_DELAY_MS 10u /* let frames gather into one datagram */
#define BACKOFF_MS 3000u

typedef struct step {
    const char* command;
    uint32_t timeout_ms;
} step;

#if APP_WIFI_STATION
#define ESP_BROADCAST "255.255.255.255"
static const step steps[] = {
    { "AT", 500u },
    { "ATE0", 500u },
    { "AT+CWMODE=1", 2000u },
    { "AT+CWJAP=\"" APP_WIFI_SSID "\",\"" APP_WIFI_PASSWORD "\"", 20000u },
    { "AT+CIPMUX=0", 1000u },
    { "AT+CIPSTART=\"UDP\",\"" ESP_BROADCAST "\"," STR(APP_WIFI_UDP_PORT) "," STR(
          APP_WIFI_UDP_PORT) ",2",
      5000u },
};
#else
#define ESP_BROADCAST "192.168.4.255"
static const step steps[] = {
    { "AT", 500u },
    { "ATE0", 500u },
    { "AT+CWMODE=2", 2000u },
    { "AT+CWSAP=\"" APP_WIFI_AP_SSID "\",\"" APP_WIFI_AP_PASSWORD "\"," STR(APP_WIFI_AP_CHANNEL) ",3",
      5000u },
    { "AT+CIPMUX=0", 1000u },
    { "AT+CIPSTART=\"UDP\",\"" ESP_BROADCAST "\"," STR(APP_WIFI_UDP_PORT) "," STR(
          APP_WIFI_UDP_PORT) ",2",
      5000u },
};
#endif
#define STEP_COUNT (sizeof steps / sizeof steps[0])
#define AT_ATTEMPTS 10u /* "AT" until the module answers (it may still be booting) */

static serial_port* port;
static esp01_state state;
static size_t step_index;
static uint32_t step_attempts;
static uint32_t deadline_ms;
static uint32_t failures;

static uint8_t tx_storage[2048];
static ring_buffer tx_ring;
static uint8_t rx_storage[1024];
static ring_buffer rx_ring;
static uint8_t datagram[DATAGRAM_MAX];
static size_t datagram_length;
static uint32_t first_queued_ms;
static bool queued_waiting;

/* Reply parsing */
static char line[LINE_SIZE];
static size_t line_length;
static size_t ipd_remaining; /* payload bytes still to come */

typedef enum reply { REPLY_NONE, REPLY_OK, REPLY_ERROR, REPLY_SEND_OK, REPLY_SEND_FAIL } reply;

static void send_command(const char* command, uint32_t now_ms, uint32_t timeout_ms)
{
    serial_write_string(port, command);
    serial_write_string(port, "\r\n");
    deadline_ms = now_ms + timeout_ms;
}

static void restart(uint32_t now_ms, bool failed)
{
    if (failed)
        ++failures;
    state = failed ? ESP01_BACKOFF : ESP01_STARTING;
    step_index = 0u;
    step_attempts = 0u;
    deadline_ms = now_ms + (failed ? BACKOFF_MS : 0u);
    datagram_length = 0u;
    if (!failed)
        send_command(steps[0].command, now_ms, steps[0].timeout_ms);
}

static reply classify(const char* text, uint32_t now_ms)
{
    if (strcmp(text, "OK") == 0 || strcmp(text, "ALREADY CONNECTED") == 0)
        return REPLY_OK;
    if (strcmp(text, "ERROR") == 0 || strcmp(text, "FAIL") == 0)
        return REPLY_ERROR;
    if (strcmp(text, "SEND OK") == 0)
        return REPLY_SEND_OK;
    if (strcmp(text, "SEND FAIL") == 0)
        return REPLY_SEND_FAIL;

    /* The module rebooted or the network dropped: set up again. */
    if (strcmp(text, "ready") == 0 || strcmp(text, "WIFI DISCONNECT") == 0 ||
        strcmp(text, "CLOSED") == 0) {
        if (state != ESP01_STARTING && state != ESP01_BACKOFF)
            restart(now_ms, true);
    }
    return REPLY_NONE;
}

static void on_reply(reply r, uint32_t now_ms)
{
    switch (state) {
    case ESP01_STARTING:
        if (r == REPLY_OK) {
            if (++step_index == STEP_COUNT) {
                state = ESP01_READY;
                return;
            }
            step_attempts = 0u;
            send_command(steps[step_index].command, now_ms, steps[step_index].timeout_ms);
        } else if (r == REPLY_ERROR) {
            restart(now_ms, true);
        }
        break;

    case ESP01_WAIT_PROMPT:
        if (r == REPLY_ERROR) { /* e.g. "link is not valid" */
            restart(now_ms, true);
        }
        break;

    case ESP01_WAIT_SENT:
        if (r == REPLY_SEND_OK || r == REPLY_SEND_FAIL || r == REPLY_ERROR) {
            if (r != REPLY_SEND_OK)
                ++failures; /* the datagram is lost: UDP anyway */
            datagram_length = 0u;
            state = ESP01_READY;
        }
        break;

    default:
        break;
    }
}

/* "+IPD,<length>:" (CIPMUX=0) or "+IPD,<length>,<ip>,<port>:" (CIPDINFO=1). */
static bool start_ipd(void)
{
    if (line_length < 6u || strncmp(line, "+IPD,", 5u) != 0)
        return false;
    size_t length = 0u;
    for (size_t i = 5u; i < line_length && line[i] >= '0' && line[i] <= '9'; ++i)
        length = length * 10u + (size_t)(line[i] - '0');
    ipd_remaining = length;
    line_length = 0u;
    return true;
}

static void parse(uint8_t byte, uint32_t now_ms)
{
    if (ipd_remaining > 0u) {
        ring_put(&rx_ring, byte);
        --ipd_remaining;
        return;
    }

    if (byte == '>' && state == ESP01_WAIT_PROMPT && line_length == 0u) {
        /* The prompt comes without a line end. */
        serial_write(port, datagram, datagram_length);
        state = ESP01_WAIT_SENT;
        deadline_ms = now_ms + 2000u;
        return;
    }

    if (byte == ':' && start_ipd())
        return;

    if (byte == '\n') {
        while (line_length > 0u && (line[line_length - 1u] == '\r' || line[line_length - 1u] == ' '))
            --line_length;
        line[line_length] = '\0';
        if (line_length > 0u)
            on_reply(classify(line, now_ms), now_ms);
        line_length = 0u;
        return;
    }

    if (line_length < LINE_SIZE - 1u)
        line[line_length++] = (char)byte;
}

void esp01_init(serial_port* serial)
{
    port = serial;
    ring_init(&tx_ring, tx_storage, sizeof tx_storage);
    ring_init(&rx_ring, rx_storage, sizeof rx_storage);
    line_length = 0u;
    ipd_remaining = 0u;
    failures = 0u;
    queued_waiting = false;
    if (port->uart->Init.BaudRate != APP_WIFI_BAUD)
        serial_set_baud(port, APP_WIFI_BAUD);
    restart(HAL_GetTick(), false);
}

void esp01_poll(uint32_t now_ms)
{
    serial_poll(port);

    uint8_t byte = 0u;
    while (serial_read(port, &byte))
        parse(byte, now_ms);

    const bool late = (int32_t)(now_ms - deadline_ms) >= 0;
    switch (state) {
    case ESP01_BACKOFF:
        if (late)
            restart(now_ms, false);
        break;

    case ESP01_STARTING:
        if (late) {
            /* The first "AT" is repeated while the module boots. */
            if (step_index == 0u && ++step_attempts < AT_ATTEMPTS)
                send_command(steps[0].command, now_ms, steps[0].timeout_ms);
            else
                restart(now_ms, true);
        }
        break;

    case ESP01_WAIT_PROMPT:
    case ESP01_WAIT_SENT:
        if (late)
            restart(now_ms, true);
        break;

    case ESP01_READY: {
        const size_t queued = ring_count(&tx_ring);
        if (queued == 0u) {
            queued_waiting = false;
            break;
        }
        if (!queued_waiting) {
            queued_waiting = true;
            first_queued_ms = now_ms;
        }
        if ((uint32_t)(now_ms - first_queued_ms) < BATCH_DELAY_MS && queued < DATAGRAM_MAX / 2u)
            break;

        datagram_length = 0u;
        while (datagram_length < DATAGRAM_MAX && ring_get(&tx_ring, &datagram[datagram_length]))
            ++datagram_length;
        queued_waiting = false;

        char command[24];
        snprintf(command, sizeof command, "AT+CIPSEND=%u", (unsigned)datagram_length);
        state = ESP01_WAIT_PROMPT;
        send_command(command, now_ms, 1000u);
        break;
    }
    }
}

bool esp01_ready(void)
{
    return state == ESP01_READY || state == ESP01_WAIT_PROMPT || state == ESP01_WAIT_SENT;
}

bool esp01_write(const uint8_t* data, size_t length)
{
    if (!esp01_ready())
        return false;
    return ring_put_all(&tx_ring, data, length);
}

size_t esp01_tx_space(void)
{
    return ring_space(&tx_ring);
}

bool esp01_read(uint8_t* byte)
{
    return ring_get(&rx_ring, byte);
}

esp01_state esp01_get_state(void)
{
    return state;
}

uint32_t esp01_get_failures(void)
{
    return failures;
}
