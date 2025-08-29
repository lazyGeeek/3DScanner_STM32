#include "gy_86.h"

#define MPU6050_ADDR      0xD0 //Already Left Shifted
#define CONFIG_REG        0x1A
#define GYRO_CONFIG_REG   0x1B
#define ACCEL_CONFIG_REG  0x1C
#define SMPLRT_DIV_REG    0x19
#define INT_PIN_CFG       0x37
#define INT_ENABLE_REG    0x38
#define INT_STATUS_REG    0x3A
#define ACCEL_XOUT_H_REG  0x3B
#define TEMP_OUT_H_REG    0x41
#define GYRO_XOUT_H_REG   0x43
#define MAGNET_XOUT_H_REG 0x49
#define USER_CTRL_REG     0x6A
#define PWR_MGMT_1_REG    0x6B
#define WHO_AM_I_REG      0x75

#define HMC5883L_ADDRESS              0x1E // Not Left Shifted
#define HMC5883L_REG_CONFIG_A         (0x00)
#define HMC5883L_REG_CONFIG_B         (0x01)
#define HMC5883L_REG_MODE             (0x02)
#define HMC5883L_REG_OUT_X_M          (0x03)
#define HMC5883L_REG_OUT_X_L          (0x04)
#define HMC5883L_REG_OUT_Z_M          (0x05)
#define HMC5883L_REG_OUT_Z_L          (0x06)
#define HMC5883L_REG_OUT_Y_M          (0x07)
#define HMC5883L_REG_OUT_Y_L          (0x08)
#define HMC5883L_REG_STATUS           (0x09)
#define HMC5883L_REG_IDENT_A          (0x0A)
#define HMC5883L_REG_IDENT_B          (0x0B)
#define HMC5883L_REG_IDENT_C          (0x0C)

#define HMC5883L_MAX_RETRY_COUNT 200

#define ACCEL_Z_CORRECTOR 14418.0f
#define I2C_TIMEOUT 100
#define COMMAND_TIMEOUT 10
uint32_t timer = 0;
uint8_t data = 0;

uint8_t MPU6050_Init( I2C_HandleTypeDef* i2c )
{
    uint8_t check;

    // Check device ID WHO_AM_I
    HAL_I2C_Mem_Read( i2c, MPU6050_ADDR, WHO_AM_I_REG, 1, &check, 1, I2C_TIMEOUT );
    
    // 0x68 will be returned by the sensor if everything goes well
    if ( check != 0x68 )
        return 1;

    // Power management register 0x6B we should write all 0's to wake the sensor up
    data = 0;
    HAL_I2C_Mem_Write( i2c, MPU6050_ADDR, PWR_MGMT_1_REG, 1, &data, 1, I2C_TIMEOUT );
    HAL_Delay( COMMAND_TIMEOUT );

    // Set No Sampling
    HAL_I2C_Mem_Write( i2c, MPU6050_ADDR, SMPLRT_DIV_REG, 1, &data, 1, I2C_TIMEOUT );
    HAL_Delay( COMMAND_TIMEOUT );

    // Digital Low Pass Filter Settings
    HAL_I2C_Mem_Write( i2c, MPU6050_ADDR, CONFIG_REG, 1, &data, 1, I2C_TIMEOUT );
    HAL_Delay( COMMAND_TIMEOUT );

    /* Set accelerometer configuration in ACCEL_CONFIG Register
        XA_ST=0, YA_ST=0, ZA_ST=0, FS_SEL=0 -> +/- 2g

        | AFS_SEL | Full Scale Range | LSB Sensitivity
        |    0    |     +/- 2g       |   16384 LSB/g
        |    1    |     +/- 4g       |    8192 LSB/g
        |    2    |     +/- 8g       |    4096 LSB/g
        |    3    |     +/- 16g      |    2048 LSB/g
    */

    HAL_I2C_Mem_Write( i2c, MPU6050_ADDR, ACCEL_CONFIG_REG, 1, &data, 1, I2C_TIMEOUT );
    HAL_Delay( COMMAND_TIMEOUT );

    /* Set Gyroscopic configuration in GYRO_CONFIG Register
        XG_ST=0, YG_ST=0, ZG_ST=0, FS_SEL=0 -> +/- 250 °/s

        | AFS_SEL | Full Scale Range | LSB Sensitivity
        |    0    |   +/- 250 °/s    |   131 LSB/°/s
        |    1    |   +/- 500 °/s    |   65.5 LSB/°/s
        |    2    |   +/- 1000 °/s   |   32.8 LSB/°/s
        |    3    |   +/- 2000 °/s   |   16.4 LSB/°/s
    */
    data = 0x00;
    HAL_I2C_Mem_Write( i2c, MPU6050_ADDR, GYRO_CONFIG_REG, 1, &data, 1, I2C_TIMEOUT );
    HAL_Delay( COMMAND_TIMEOUT );

    return 0;
}

void MPU6050_Bypass( I2C_HandleTypeDef* i2c )
{
    // Master Disable
	data = 0x0; // 0b00000000;
	HAL_I2C_Mem_Write( i2c, MPU6050_ADDR, USER_CTRL_REG, 1, &data, 1, I2C_TIMEOUT );
	HAL_Delay( COMMAND_TIMEOUT );

    // Bypass Enable
	data = 0x02; // 0b00000010;
	HAL_I2C_Mem_Write( i2c, MPU6050_ADDR, INT_PIN_CFG, 1, &data, 1, I2C_TIMEOUT ); 
	HAL_Delay( COMMAND_TIMEOUT );
}

void MPU6050_Master( I2C_HandleTypeDef* i2c )
{
    // Disable Bypass
	data = 0x00;
	HAL_I2C_Mem_Write( i2c, MPU6050_ADDR, INT_PIN_CFG, 1, &data, 1, I2C_TIMEOUT ); 
	HAL_Delay( COMMAND_TIMEOUT );

    // Master Enable
	data = 0x22; // 0b00100010;
	HAL_I2C_Mem_Write( i2c, MPU6050_ADDR, USER_CTRL_REG, 1, &data, 1, I2C_TIMEOUT ); 
	HAL_Delay( COMMAND_TIMEOUT );

    // Master Clock to 400kHz
	data = 0x0D; // 0b00001101;
	HAL_I2C_Mem_Write( i2c, MPU6050_ADDR, 0x24, 1, &data, 1, I2C_TIMEOUT ); 
	HAL_Delay( COMMAND_TIMEOUT );

	data = 0x00;
	HAL_I2C_Mem_Write( i2c, MPU6050_ADDR, PWR_MGMT_1_REG, 1, &data, 1, I2C_TIMEOUT );
	HAL_Delay( COMMAND_TIMEOUT );
}

uint8_t HMC5883L_Setup( I2C_HandleTypeDef* i2c )
{
    // Fill Slave0 DO
	data = 0x18; // 0b00011000; 
	HAL_I2C_Mem_Write( i2c, HMC5883L_ADDRESS << 1, 0x00, 1, &data, 1, I2C_TIMEOUT );
	HAL_Delay( COMMAND_TIMEOUT );

	data = 0x20; // 0b00100000;
	HAL_I2C_Mem_Write( i2c, HMC5883L_ADDRESS << 1, 0x01, 1, &data, 1, I2C_TIMEOUT );
	HAL_Delay( COMMAND_TIMEOUT );

    // Mode: Continuous
	data = 0x00;
	HAL_I2C_Mem_Write( i2c, HMC5883L_ADDRESS << 1, 0x02, 1, &data, 1, I2C_TIMEOUT );

    for ( int retryCount = 0; retryCount < HMC5883L_MAX_RETRY_COUNT; ++retryCount )
    {
        HAL_Delay( COMMAND_TIMEOUT );
        HAL_I2C_Mem_Read( i2c, HMC5883L_ADDRESS << 1, HMC5883L_REG_IDENT_A, 1, &data, 1, I2C_TIMEOUT );

        if ( data == 'H' )
            return 0;
    }

    return 1;
}

void MPU6050_Slave_Read( I2C_HandleTypeDef* i2c )
{
    // Access Slave into read mode
	data = HMC5883L_ADDRESS | 0x80;
	HAL_I2C_Mem_Write( i2c, MPU6050_ADDR, 0x25, 1, &data, 1, I2C_TIMEOUT );
	HAL_Delay( COMMAND_TIMEOUT );

    // Slave REG for reading to take place
	data = 0x03;
	HAL_I2C_Mem_Write( i2c, MPU6050_ADDR, 0x26, 1, &data, 1, I2C_TIMEOUT );
	HAL_Delay( COMMAND_TIMEOUT );

    // Number of data bytes
	data = 0x80 | 0x06;
	HAL_I2C_Mem_Write( i2c, MPU6050_ADDR, 0x27, 1, &data, 1, I2C_TIMEOUT );
	HAL_Delay( COMMAND_TIMEOUT );
}

uint8_t MPU6050_DataReady( I2C_HandleTypeDef* i2c )
{
	HAL_I2C_Mem_Read( i2c, MPU6050_ADDR, INT_STATUS_REG, 1, &data, 1, I2C_TIMEOUT );
	return data;
}

void GY_86_Read_Accel( I2C_HandleTypeDef* i2c, GY_86_t* output, uint32_t* dt )
{
    uint8_t data[ 6 ];

    // Read 6 BYTES of data starting from ACCEL_XOUT_H register
    HAL_I2C_Mem_Read( i2c, MPU6050_ADDR, ACCEL_XOUT_H_REG, 1, data, 6, I2C_TIMEOUT );

    output->Accel_X_RAW = ( int16_t )( data[ 0 ] << 8 | data[ 1 ] );
    output->Accel_Y_RAW = ( int16_t )( data[ 2 ] << 8 | data[ 3 ] );
    output->Accel_Z_RAW = ( int16_t )( data[ 4 ] << 8 | data[ 5 ] );

    /** Convert the RAW values into acceleration in 'g' by
        dividing to the LSB Sensitivity which is 16384.0

        | AFS_SEL | Full Scale Range | LSB Sensitivity
        |    0    |     +/- 2g       |   16384 LSB/g
        |    1    |     +/- 4g       |    8192 LSB/g
        |    2    |     +/- 8g       |    4096 LSB/g
        |    3    |     +/- 16g      |    2048 LSB/g

    */
    output->Ax = output->Accel_X_RAW / 16384.0f;
    output->Ay = output->Accel_Y_RAW / 16384.0f;
    output->Az = output->Accel_Z_RAW / ACCEL_Z_CORRECTOR;

    if ( dt )
    {
        *dt = HAL_GetTick() - timer;
        timer = HAL_GetTick();
    }
}

void GY_86_Read_Gyro( I2C_HandleTypeDef* i2c, GY_86_t* output, uint32_t* dt )
{
    uint8_t data[ 6 ];

    // Read 6 BYTES of data starting from GYRO_XOUT_H register
    HAL_I2C_Mem_Read( i2c, MPU6050_ADDR, GYRO_XOUT_H_REG, 1, data, 6, I2C_TIMEOUT );

    output->Gyro_X_RAW = ( int16_t )( data[ 0 ] << 8 | data[ 1 ] );
    output->Gyro_Y_RAW = ( int16_t )( data[ 2 ] << 8 | data[ 3 ] );
    output->Gyro_Z_RAW = ( int16_t )( data[ 4 ] << 8 | data[ 5 ] );

    /* Convert the RAW values into dps (°/s) by dividing to the LSB Sensitivity
       which is 131.0 LSB/°/s

        | AFS_SEL | Full Scale Range | LSB Sensitivity
        |    0    |   +/- 250 °/s    |   131.0 LSB/°/s
        |    1    |   +/- 500 °/s    |   65.5 LSB/°/s
        |    2    |   +/- 1000 °/s   |   32.8 LSB/°/s
        |    3    |   +/- 2000 °/s   |   16.4 LSB/°/s
    */
    output->Gx = output->Gyro_X_RAW / 131.0f;
    output->Gy = output->Gyro_Y_RAW / 131.0f;
    output->Gz = output->Gyro_Z_RAW / 131.0f;

    if ( dt )
    {
        *dt = HAL_GetTick() - timer;
        timer = HAL_GetTick();
    }
}

void GY_86_Read_Magnet( I2C_HandleTypeDef* i2c, GY_86_t* output, uint32_t* dt )//, bool offset )
{
    uint8_t data[ 6 ];

    // Read 6 BYTES of data starting from ACCEL_XOUT_H register
    HAL_I2C_Mem_Read( i2c, MPU6050_ADDR, MAGNET_XOUT_H_REG, 1, data, 6, I2C_TIMEOUT );

    output->Mag_X_RAW = ( int16_t )( data[ 0 ] << 8 | data[ 1 ] );
    output->Mag_Y_RAW = ( int16_t )( data[ 2 ] << 8 | data[ 3 ] );
    output->Mag_Z_RAW = ( int16_t )( data[ 4 ] << 8 | data[ 5 ] );

    output->Mx = output->Mag_X_RAW / 1090.0f;
    output->My = output->Mag_Y_RAW / 1090.0f;
    output->Mz = output->Mag_Z_RAW / 1090.0f;

    if ( dt )
    {
        *dt = HAL_GetTick() - timer;
        timer = HAL_GetTick();
    }
}

void GY_86_Read_Temp( I2C_HandleTypeDef* i2c, float* temperature, uint32_t* dt )
{
    uint8_t data[ 2 ];
    int16_t temp = 0;

    // Read 2 BYTES of data starting from TEMP_OUT_H_REG register
    HAL_I2C_Mem_Read( i2c, MPU6050_ADDR, TEMP_OUT_H_REG, 1, data, 2, I2C_TIMEOUT );

    temp = ( int16_t )( data[ 0 ] << 8 | data[ 1 ] );
    *temperature = ( float )( ( int16_t )temp / ( float )340.0 + ( float )36.53 );

    if ( dt )
    {
        *dt = HAL_GetTick() - timer;
        timer = HAL_GetTick();
    }
}

void GY_86_Read_All( I2C_HandleTypeDef* i2c , GY_86_t* output, uint32_t* dt)
{
    GY_86_Read_Accel( i2c, output, NULL );
    GY_86_Read_Gyro( i2c, output, NULL );
    GY_86_Read_Magnet( i2c, output, NULL ); //, true );
    GY_86_Read_Temp( i2c, &( output->Temperature ), NULL );

    *dt = HAL_GetTick() - timer;
    timer = HAL_GetTick();
}
