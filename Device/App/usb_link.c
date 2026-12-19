#include "usb_link.h"

#include "ring_buffer.h"

#include "usb_device.h"
#include "usbd_cdc.h"
#include "usbd_cdc_if.h"

#include <string.h>

extern USBD_HandleTypeDef hUsbDeviceFS;

#define USB_TX_SIZE 4096u
#define USB_RX_SIZE 512u
#define USB_PACKET 64u
#define USB_CHUNK 512u

static uint8_t tx_storage[USB_TX_SIZE];
static uint8_t rx_storage[USB_RX_SIZE];
static ring_buffer tx_ring;
static ring_buffer rx_ring;
static uint8_t chunk[USB_CHUNK]; /* owned by the endpoint until TxState clears */

void usb_link_init(void)
{
    ring_init(&tx_ring, tx_storage, sizeof tx_storage);
    ring_init(&rx_ring, rx_storage, sizeof rx_storage);
}

bool usb_link_connected(void)
{
    return hUsbDeviceFS.dev_state == USBD_STATE_CONFIGURED;
}

bool usb_link_write(const uint8_t* data, size_t length)
{
    if (!usb_link_connected())
        return false;
    return ring_put_all(&tx_ring, data, length);
}

size_t usb_link_tx_space(void)
{
    return ring_space(&tx_ring);
}

bool usb_link_read(uint8_t* byte)
{
    return ring_get(&rx_ring, byte);
}

void usb_link_poll(void)
{
    if (!usb_link_connected()) {
        ring_skip(&tx_ring, ring_count(&tx_ring)); /* nobody to send to */
        return;
    }

    const USBD_CDC_HandleTypeDef* cdc = (const USBD_CDC_HandleTypeDef*)hUsbDeviceFS.pClassData;
    if (cdc == NULL || cdc->TxState != 0u)
        return;

    const uint8_t* data = NULL;
    size_t length = ring_peek_contiguous(&tx_ring, &data);
    if (length == 0u)
        return;
    if (length > USB_CHUNK)
        length = USB_CHUNK;
    /* A transfer that fills its last packet needs a zero-length packet to end,
     * which this CDC class doesn't send: keep one byte for the next transfer. */
    if (length % USB_PACKET == 0u && length > 1u)
        --length;

    memcpy(chunk, data, length);
    if (CDC_Transmit_FS(chunk, (uint16_t)length) == USBD_OK)
        ring_skip(&tx_ring, length);
}

void usb_link_on_receive(const uint8_t* data, uint32_t length)
{
    for (uint32_t i = 0; i < length; ++i)
        ring_put(&rx_ring, data[i]);
}
