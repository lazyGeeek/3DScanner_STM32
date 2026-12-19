/*
 * USB CDC (virtual COM port) with a transmit queue: frames are queued and
 * sent as the host takes them, instead of being dropped while the endpoint
 * is busy.
 */
#ifndef USB_LINK_H
#define USB_LINK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

void usb_link_init(void);

/* True once the host has configured the device. */
bool usb_link_connected(void);

/* Queues data; false (nothing queued) if it doesn't fit. */
bool usb_link_write(const uint8_t* data, size_t length);
size_t usb_link_tx_space(void);

bool usb_link_read(uint8_t* byte);

/* Call from the main loop: hands queued data to the endpoint. */
void usb_link_poll(void);

/* From CDC_Receive_FS (interrupt). */
void usb_link_on_receive(const uint8_t* data, uint32_t length);

#endif /* USB_LINK_H */
