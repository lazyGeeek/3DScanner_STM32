#include "serial_port.h"

#include <string.h>

static void start_rx(serial_port* port)
{
    if (HAL_UART_Receive_IT(port->uart, &port->rx_byte, 1u) != HAL_OK)
        ++port->errors;
}

/* Starts the next transmission if none is running. Runs in thread mode and in
 * the TX-complete interrupt; interrupts are masked around the check. */
static void start_tx(serial_port* port)
{
    const uint32_t primask = __get_PRIMASK();
    __disable_irq();
    if (port->tx_in_flight == 0u) {
        const uint8_t* data = NULL;
        size_t length = ring_peek_contiguous(&port->tx, &data);
        if (length > 0xFFFFu)
            length = 0xFFFFu;
        if (length > 0u) {
            port->tx_in_flight = length;
            if (HAL_UART_Transmit_IT(port->uart, data, (uint16_t)length) != HAL_OK) {
                port->tx_in_flight = 0u;
                ++port->errors;
            }
        }
    }
    if (primask == 0u)
        __enable_irq();
}

void serial_init(serial_port* port, UART_HandleTypeDef* uart)
{
    port->uart = uart;
    ring_init(&port->rx, port->rx_storage, sizeof port->rx_storage);
    ring_init(&port->tx, port->tx_storage, sizeof port->tx_storage);
    port->tx_in_flight = 0u;
    port->errors = 0u;
    start_rx(port);
}

void serial_set_baud(serial_port* port, uint32_t baud)
{
    HAL_UART_Abort(port->uart);
    port->uart->Init.BaudRate = baud;
    if (HAL_UART_Init(port->uart) != HAL_OK)
        ++port->errors;
    ring_init(&port->rx, port->rx_storage, sizeof port->rx_storage);
    ring_init(&port->tx, port->tx_storage, sizeof port->tx_storage);
    port->tx_in_flight = 0u;
    start_rx(port);
}

bool serial_write(serial_port* port, const uint8_t* data, size_t length)
{
    if (!ring_put_all(&port->tx, data, length))
        return false;
    start_tx(port);
    return true;
}

bool serial_write_string(serial_port* port, const char* text)
{
    return serial_write(port, (const uint8_t*)text, strlen(text));
}

size_t serial_tx_space(const serial_port* port)
{
    return ring_space(&port->tx);
}

bool serial_tx_idle(const serial_port* port)
{
    return port->tx_in_flight == 0u && ring_count(&port->tx) == 0u;
}

bool serial_read(serial_port* port, uint8_t* byte)
{
    return ring_get(&port->rx, byte);
}

void serial_poll(serial_port* port)
{
    if (port->uart->RxState == HAL_UART_STATE_READY)
        start_rx(port); /* stopped by an error */
    start_tx(port);
}

void serial_on_rx(serial_port* port)
{
    ring_put(&port->rx, port->rx_byte);
    start_rx(port);
}

void serial_on_tx(serial_port* port)
{
    ring_skip(&port->tx, port->tx_in_flight);
    port->tx_in_flight = 0u;
    start_tx(port);
}

void serial_on_error(serial_port* port)
{
    ++port->errors;
    /* Overrun or noise (likely on the radio): clear and listen again. Data
     * framing is checked by the protocol's CRC. */
    __HAL_UART_CLEAR_OREFLAG(port->uart);
    if (port->uart->RxState == HAL_UART_STATE_READY)
        start_rx(port);
    if (port->uart->gState == HAL_UART_STATE_READY && port->tx_in_flight != 0u) {
        /* The transfer was aborted: send what's left again. */
        port->tx_in_flight = 0u;
        start_tx(port);
    }
}
