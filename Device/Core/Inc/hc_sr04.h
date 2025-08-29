#ifndef __HC_SR04
#define __HC_SR04

#ifdef __cplusplus
extern "C"
{
#endif

#include <stdint.h>
#include "stm32f4xx_hal.h"

void HC_SR04_Init( TIM_HandleTypeDef* htim );
void HC_SR04_Read( TIM_HandleTypeDef* htim, uint32_t* output );

#ifdef __cplusplus
}
#endif

#endif /* __HC_SR04 */
