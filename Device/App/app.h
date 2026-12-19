/*
 * The scanner application: reads the GY-86 and the HC-SR04, runs the shared
 * navigation (the same code the Visualizer's simulator runs), and streams
 * the pose over USB, Wi-Fi (ESP-01) and radio (HC-12) at once.
 */
#ifndef APP_H
#define APP_H

#include "stm32f4xx_hal.h"

typedef struct app_peripherals {
    I2C_HandleTypeDef* i2c;     /* GY-86 */
    TIM_HandleTypeDef* timer;   /* 1 MHz, for the HC-SR04 */
    UART_HandleTypeDef* wifi;   /* ESP-01 */
    UART_HandleTypeDef* radio;  /* HC-12 */
} app_peripherals;

void app_init(const app_peripherals* peripherals);

/* One pass of the main loop: never blocks. */
void app_poll(void);

#endif /* APP_H */
