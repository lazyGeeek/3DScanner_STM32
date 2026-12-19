/*
 * Microsecond time from the Cortex-M4 cycle counter (DWT).
 */
#ifndef TIMEBASE_H
#define TIMEBASE_H

#include <stdint.h>

void timebase_init(void);

/* Microseconds since timebase_init(). Call at least every 40 s (it extends
 * the 32-bit cycle counter). */
uint64_t timebase_us(void);

/* Milliseconds since timebase_init(), wrapping. */
uint32_t timebase_ms(void);

void timebase_delay_us(uint32_t us);

#endif /* TIMEBASE_H */
