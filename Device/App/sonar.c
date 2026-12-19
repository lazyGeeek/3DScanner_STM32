#include "sonar.h"

#include "app_config.h"
#include "timebase.h"

#define TRIG_PORT GPIOA
#define TRIG_PIN GPIO_PIN_4
#define ECHO_PORT GPIOA
#define ECHO_PIN GPIO_PIN_1

#define ECHO_TIMEOUT_MS 40u /* the HC-SR04 gives up after ~38 ms */

typedef enum sonar_state { SONAR_IDLE, SONAR_WAITING, SONAR_DONE } sonar_state;

static TIM_HandleTypeDef* timer;
static volatile sonar_state state = SONAR_IDLE;
static volatile uint16_t echo_start;
static volatile uint16_t echo_width_us;
static volatile bool echo_started;
static uint32_t ping_ms;
static bool have_result;
static bool result_valid;
static uint16_t result_width_us;

void sonar_init(TIM_HandleTypeDef* tim)
{
    timer = tim;
    HAL_TIM_Base_Start(timer); /* TIM3: 96 MHz / 96 = 1 MHz, free running */
    HAL_GPIO_WritePin(TRIG_PORT, TRIG_PIN, GPIO_PIN_RESET);
    state = SONAR_IDLE;
}

void sonar_on_echo_edge(void)
{
    const uint16_t now = (uint16_t)__HAL_TIM_GET_COUNTER(timer);
    if (state != SONAR_WAITING)
        return;

    if (HAL_GPIO_ReadPin(ECHO_PORT, ECHO_PIN) == GPIO_PIN_SET) {
        echo_start = now;
        echo_started = true;
    } else if (echo_started) {
        echo_width_us = (uint16_t)(now - echo_start); /* wraps every 65.5 ms */
        state = SONAR_DONE;
    }
}

void sonar_poll(uint32_t now_ms)
{
    switch (state) {
    case SONAR_IDLE:
        if ((uint32_t)(now_ms - ping_ms) >= APP_SONAR_PERIOD_MS) {
            ping_ms = now_ms;
            echo_started = false;
            state = SONAR_WAITING;
            HAL_GPIO_WritePin(TRIG_PORT, TRIG_PIN, GPIO_PIN_SET);
            timebase_delay_us(10u);
            HAL_GPIO_WritePin(TRIG_PORT, TRIG_PIN, GPIO_PIN_RESET);
        }
        break;

    case SONAR_WAITING:
        if ((uint32_t)(now_ms - ping_ms) >= ECHO_TIMEOUT_MS) {
            state = SONAR_IDLE; /* nothing in range, or no sensor */
            have_result = true;
            result_valid = false;
        }
        break;

    case SONAR_DONE:
        result_width_us = echo_width_us;
        have_result = true;
        result_valid = true;
        state = SONAR_IDLE;
        break;
    }
}

bool sonar_take(float temperature_c, float* distance_m)
{
    if (!have_result)
        return false;
    have_result = false;

    *distance_m = -1.0f;
    if (!result_valid)
        return true;

    if (!(temperature_c > -40.0f && temperature_c < 85.0f))
        temperature_c = 20.0f;
    const float speed = 331.3f + 0.606f * temperature_c; /* m/s */
    const float distance = (float)result_width_us * 1e-6f * speed * 0.5f;
    if (distance >= APP_SONAR_MIN_RANGE && distance <= APP_SONAR_MAX_RANGE)
        *distance_m = distance;
    return true;
}
