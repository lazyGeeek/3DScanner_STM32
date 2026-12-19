/*
 * HC-SR04 ultrasonic rangefinder without busy-waiting: the echo pulse is
 * timed by an EXTI interrupt on both edges against TIM3 (1 MHz).
 * Trig: PA4. Echo: PA1 (5 V tolerant with its pull resistors off; a 1 k / 2 k
 * divider to 3.3 V is still the safer choice).
 */
#ifndef SONAR_H
#define SONAR_H

#include "stm32f4xx_hal.h"

#include <stdbool.h>
#include <stdint.h>

void sonar_init(TIM_HandleTypeDef* timer);

/* Triggers pings and times out lost echoes; call often. */
void sonar_poll(uint32_t now_ms);

/*
 * True once per ping with its result: the distance in metres, or a negative
 * value if there was no echo in range. temperature_c corrects the speed of
 * sound (use 20 if unknown).
 */
bool sonar_take(float temperature_c, float* distance_m);

/* From HAL_GPIO_EXTI_Callback for the echo pin. */
void sonar_on_echo_edge(void);

#endif /* SONAR_H */
