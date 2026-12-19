/*
 * Scanner firmware settings. Edit these before building.
 */
#ifndef APP_CONFIG_H
#define APP_CONFIG_H

#include <scanner/protocol.h>

/* ---- Firmware ------------------------------------------------------------------ */

#define APP_FIRMWARE_MAJOR 2u
#define APP_FIRMWARE_MINOR 0u

/* Fusion rate: the MPU6050 samples at 1 kHz / (1 + SMPLRT_DIV) with its DLPF on. */
#define APP_SAMPLE_RATE_HZ 200u

/* ---- Wi-Fi: ESP-01 (ESP8266, stock AT firmware) on USART1 (PA9 TX, PA10 RX) ---- */

/*
 * 1: join an existing network (APP_WIFI_SSID / APP_WIFI_PASSWORD).
 * 0: be an access point (APP_WIFI_AP_SSID / APP_WIFI_AP_PASSWORD); join it
 *    from the PC. The ESP-01 is then 192.168.4.1.
 */
#define APP_WIFI_STATION 1

#define APP_WIFI_SSID "your-network"
#define APP_WIFI_PASSWORD "your-password"

#define APP_WIFI_AP_SSID "Scanner"
#define APP_WIFI_AP_PASSWORD "scanner-1234" /* 8 characters or more */
#define APP_WIFI_AP_CHANNEL 6

/* The ESP-01's AT firmware baud rate (most ship at 115200). */
#define APP_WIFI_BAUD 115200u
/* A plain number: it is pasted into the AT command text. */
#define APP_WIFI_UDP_PORT 4210
_Static_assert(APP_WIFI_UDP_PORT == SCANNER_UDP_PORT, "the Visualizer listens on SCANNER_UDP_PORT");

/* ---- Radio: HC-12 (433 MHz) on USART2 (PA2 TX, PA3 RX) -------------------------- */

/* Must match the HC-12 (factory default 9600, FU3, channel 1). */
#define APP_RADIO_BAUD 9600u

/* ---- Default streams (the Visualizer sends its own on connect) ------------------- */

#define APP_USB_RATE_HZ 50u
#define APP_WIFI_RATE_HZ 25u
#define APP_RADIO_RATE_HZ 10u /* compact frames: 35 B each, 9600 baud carries ~27/s */

/* ---- Magnetometer -------------------------------------------------------------- */

/*
 * HMC5883L axes in the MPU6050's frame. The default, (-X, -Y, -Z), fits the
 * usual GY-86 layout; if the heading turns the wrong way, see the README.
 * Format: { { source x, source y, source z }, { sign x, sign y, sign z } }
 */
#define APP_MAG_AXIS_MAP { { 0u, 1u, 2u }, { -1, -1, -1 } }

/* ---- Rangefinder: HC-SR04 (Trig PA4, Echo PA1; see the README on 5 V) ------------ */

#define APP_SONAR_PERIOD_MS 50u    /* 20 Hz; the HC-SR04 needs >= 50 ms between pings */
#define APP_SONAR_MIN_RANGE 0.02f  /* m */
#define APP_SONAR_MAX_RANGE 4.0f   /* m */

#endif /* APP_CONFIG_H */
