/*
 * Interrupt-driven UART with receive and transmit queues, on top of the HAL.
 */
#ifndef SERIAL_PORT_H
#define SERIAL_PORT_H

#include "ring_buffer.h"

#include "stm32f4xx_hal.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define SERIAL_RX_SIZE 1024u
#define SERIAL_TX_SIZE 2048u

typedef struct serial_port {
    UART_HandleTypeDef* uart;
    ring_buffer rx;
    ring_buffer tx;
    uint8_t rx_storage[SERIAL_RX_SIZE];
    uint8_t tx_storage[SERIAL_TX_SIZE];
    uint8_t rx_byte;
    volatile size_t tx_in_flight; /* bytes handed to the HAL */
    volatile uint32_t errors;
} serial_port;

void serial_init(serial_port* port, UART_HandleTypeDef* uart);

/* Changes the baud rate (drops queued data). */
void serial_set_baud(serial_port* port, uint32_t baud);

/* Queues data; false (and nothing queued) if it doesn't fit. */
bool serial_write(serial_port* port, const uint8_t* data, size_t length);
bool serial_write_string(serial_port* port, const char* text);
size_t serial_tx_space(const serial_port* port);
bool serial_tx_idle(const serial_port* port);

bool serial_read(serial_port* port, uint8_t* byte);

/* Call from the main loop: restarts transmission and reception if needed. */
void serial_poll(serial_port* port);

/* Called from the HAL callbacks in app.c. */
void serial_on_rx(serial_port* port);
void serial_on_tx(serial_port* port);
void serial_on_error(serial_port* port);

#endif /* SERIAL_PORT_H */
