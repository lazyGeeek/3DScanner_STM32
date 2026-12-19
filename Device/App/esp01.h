/*
 * ESP-01 (ESP8266 with Espressif's stock AT firmware) as a UDP link.
 *
 * The module joins a network (or becomes an access point), then opens a UDP
 * "connection" to the broadcast address on SCANNER_UDP_PORT with remote mode
 * 2: as soon as the Visualizer sends anything, replies go straight to it.
 * Queued frames are sent in batches with AT+CIPSEND; received datagrams
 * (+IPD) are passed on as a byte stream.
 */
#ifndef ESP01_H
#define ESP01_H

#include "serial_port.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum esp01_state {
    ESP01_STARTING,   /* running the set-up commands */
    ESP01_READY,      /* UDP open, idle */
    ESP01_WAIT_PROMPT, /* AT+CIPSEND sent, waiting for '>' */
    ESP01_WAIT_SENT,  /* data sent, waiting for SEND OK */
    ESP01_BACKOFF,    /* failed: retry later */
} esp01_state;

void esp01_init(serial_port* port);

/* Advances the set-up and the transfers; call often. */
void esp01_poll(uint32_t now_ms);

bool esp01_ready(void);

/* Queues data for the next datagram; false (nothing queued) if it doesn't fit. */
bool esp01_write(const uint8_t* data, size_t length);
size_t esp01_tx_space(void);

/* Bytes received in datagrams. */
bool esp01_read(uint8_t* byte);

esp01_state esp01_get_state(void);
uint32_t esp01_get_failures(void);

#endif /* ESP01_H */
