#include "hc_sr04.h"

#define TRIG_PIN GPIO_PIN_4
#define TRIG_PORT GPIOA
#define ECHO_PIN GPIO_PIN_3
#define ECHO_PORT GPIOA

uint32_t millis = 0;
uint32_t start_counter = 0;
uint32_t end_counter = 0;

const uint16_t send_delay = 10;
const uint16_t read_delay = 50;

void HC_SR04_Init( TIM_HandleTypeDef* htim )
{
    HAL_TIM_Base_Start( htim );
    HAL_GPIO_WritePin( TRIG_PORT, TRIG_PIN, GPIO_PIN_RESET );
}

void HC_SR04_Read( TIM_HandleTypeDef* htim, uint32_t* output )
{
    HAL_GPIO_WritePin( TRIG_PORT, TRIG_PIN, GPIO_PIN_SET );
    __HAL_TIM_SET_COUNTER( htim, 0 );

    while ( __HAL_TIM_GET_COUNTER( htim ) < send_delay );  // wait for 10 us
    
    HAL_GPIO_WritePin( TRIG_PORT, TRIG_PIN, GPIO_PIN_RESET );

    millis = HAL_GetTick();
    
    while ( !( HAL_GPIO_ReadPin( ECHO_PORT, ECHO_PIN ) ) && millis + send_delay >  HAL_GetTick() );
    
    start_counter = __HAL_TIM_GET_COUNTER( htim );
    millis = HAL_GetTick();
    
    while ( ( HAL_GPIO_ReadPin( ECHO_PORT, ECHO_PIN ) ) && millis + read_delay > HAL_GetTick() );
    
    end_counter = __HAL_TIM_GET_COUNTER( htim );

    *output = ( end_counter - start_counter ) * 0.034f / 2.0f;
}
