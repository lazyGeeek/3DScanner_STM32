#ifndef __GY_86
#define __GY_86

#ifdef __cplusplus
extern "C"
{
#endif

#include <stdint.h>
#include <stdbool.h>

#include "stm32f4xx_hal.h"

typedef struct
{
    int16_t Accel_X_RAW;
    int16_t Accel_Y_RAW;
    int16_t Accel_Z_RAW;

    float Ax;
    float Ay;
    float Az;

    int16_t Gyro_X_RAW;
    int16_t Gyro_Y_RAW;
    int16_t Gyro_Z_RAW;

    float Gx;
    float Gy;
    float Gz;

    float Temperature;

    int16_t Mag_X_RAW;
    int16_t Mag_Y_RAW;
    int16_t Mag_Z_RAW;

    float Mx;
    float My;
    float Mz;

} GY_86_t;


uint8_t MPU6050_Init( I2C_HandleTypeDef* i2c );

void MPU6050_Bypass( I2C_HandleTypeDef* i2c );
void MPU6050_Master( I2C_HandleTypeDef* i2c );
uint8_t HMC5883L_Setup( I2C_HandleTypeDef* i2c );
void MPU6050_Slave_Read( I2C_HandleTypeDef* i2c );

uint8_t MPU6050_DataReady( I2C_HandleTypeDef* i2c );

void GY_86_Read_Accel( I2C_HandleTypeDef* i2c, GY_86_t* output, uint32_t* dt );
void GY_86_Read_Gyro( I2C_HandleTypeDef* i2c, GY_86_t* output, uint32_t* dt );
void GY_86_Read_Magnet( I2C_HandleTypeDef* i2c, GY_86_t* output, uint32_t* dt );
void GY_86_Read_Temp( I2C_HandleTypeDef* i2c, float* temperature, uint32_t* dt );
void GY_86_Read_All( I2C_HandleTypeDef* i2c , GY_86_t* output, uint32_t* dt );

#ifdef __cplusplus
}
#endif

#endif /* __GY_86 */
