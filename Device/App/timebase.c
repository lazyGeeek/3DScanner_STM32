#include "timebase.h"

#include "stm32f4xx_hal.h"

static uint32_t cycles_per_us = 1u;
static uint32_t last_cycles;
static uint64_t total_cycles;

void timebase_init(void)
{
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT = 0u;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;

    cycles_per_us = HAL_RCC_GetHCLKFreq() / 1000000u;
    if (cycles_per_us == 0u)
        cycles_per_us = 1u;
    last_cycles = 0u;
    total_cycles = 0u;
}

uint64_t timebase_us(void)
{
    /* Called from the main loop only, so no locking. */
    const uint32_t now = DWT->CYCCNT;
    total_cycles += (uint32_t)(now - last_cycles);
    last_cycles = now;
    return total_cycles / cycles_per_us;
}

uint32_t timebase_ms(void)
{
    return HAL_GetTick();
}

void timebase_delay_us(uint32_t us)
{
    const uint32_t start = DWT->CYCCNT;
    const uint32_t cycles = us * cycles_per_us;
    while ((uint32_t)(DWT->CYCCNT - start) < cycles) {
    }
}
