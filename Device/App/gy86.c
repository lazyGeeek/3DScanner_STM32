#include "gy86.h"

#include "app_config.h"
#include "timebase.h"

#include <scanner/sensors.h>

#include <string.h>

/* ---- Addresses and registers ------------------------------------------------ */

#define MPU6050_ADDRESS (0x68u << 1) /* AD0 low on the GY-86 */
#define MPU_SMPLRT_DIV 0x19u
#define MPU_CONFIG 0x1Au
#define MPU_GYRO_CONFIG 0x1Bu
#define MPU_ACCEL_CONFIG 0x1Cu
#define MPU_INT_PIN_CFG 0x37u
#define MPU_INT_ENABLE 0x38u
#define MPU_INT_STATUS 0x3Au
#define MPU_ACCEL_XOUT_H 0x3Bu
#define MPU_USER_CTRL 0x6Au
#define MPU_PWR_MGMT_1 0x6Bu
#define MPU_WHO_AM_I 0x75u

#define HMC5883L_ADDRESS (0x1Eu << 1)
#define HMC_CONFIG_A 0x00u
#define HMC_CONFIG_B 0x01u
#define HMC_MODE 0x02u
#define HMC_DATA_X_MSB 0x03u
#define HMC_ID_A 0x0Au

#define MS5611_ADDRESS (0x77u << 1) /* CSB low on the GY-86 */
#define MS_RESET 0x1Eu
#define MS_CONVERT_D1_4096 0x48u
#define MS_CONVERT_D2_4096 0x58u
#define MS_ADC_READ 0x00u
#define MS_PROM_READ 0xA0u
#define MS_CONVERSION_MS 10u /* 9.04 ms at OSR 4096 */
#define MS_TEMPERATURE_EVERY 5u

#define I2C_TIMEOUT_MS 5u
#define RETRY_PERIOD_MS 1000u

/* ---- I2C helpers --------------------------------------------------------------- */

/* Frees a bus held low by a slave that lost a clock edge mid-byte: up to nine
 * clocks until SDA is released, then a STOP. */
static void recover_bus(gy86* dev)
{
    ++dev->recoveries;
    HAL_I2C_DeInit(dev->i2c);

    /* I2C1: PB6 SCL, PB7 SDA (see stm32f4xx_hal_msp.c). */
    GPIO_InitTypeDef pin = { 0 };
    pin.Pin = GPIO_PIN_6 | GPIO_PIN_7;
    pin.Mode = GPIO_MODE_OUTPUT_OD;
    pin.Pull = GPIO_NOPULL;
    pin.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_6 | GPIO_PIN_7, GPIO_PIN_SET);
    HAL_GPIO_Init(GPIOB, &pin);
    timebase_delay_us(10u);

    for (int i = 0; i < 9 && HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_7) == GPIO_PIN_RESET; ++i) {
        HAL_GPIO_WritePin(GPIOB, GPIO_PIN_6, GPIO_PIN_RESET);
        timebase_delay_us(5u);
        HAL_GPIO_WritePin(GPIOB, GPIO_PIN_6, GPIO_PIN_SET);
        timebase_delay_us(5u);
    }

    /* STOP: SDA rises while SCL is high. */
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_7, GPIO_PIN_RESET);
    timebase_delay_us(5u);
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_6, GPIO_PIN_SET);
    timebase_delay_us(5u);
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_7, GPIO_PIN_SET);
    timebase_delay_us(5u);

    HAL_I2C_Init(dev->i2c); /* MspInit restores the pins' alternate function */
}

static bool transfer_failed(gy86* dev, HAL_StatusTypeDef status)
{
    if (status == HAL_OK)
        return false;
    ++dev->errors;
    if (status == HAL_BUSY ||
        (HAL_I2C_GetError(dev->i2c) & (HAL_I2C_ERROR_BERR | HAL_I2C_ERROR_ARLO)) != 0u)
        recover_bus(dev);
    return true;
}

static bool write_register(gy86* dev, uint16_t address, uint8_t reg, uint8_t value)
{
    return !transfer_failed(dev, HAL_I2C_Mem_Write(dev->i2c, address, reg, I2C_MEMADD_SIZE_8BIT,
                                                   &value, 1u, I2C_TIMEOUT_MS));
}

static bool read_registers(gy86* dev, uint16_t address, uint8_t reg, uint8_t* data, uint16_t length)
{
    return !transfer_failed(dev, HAL_I2C_Mem_Read(dev->i2c, address, reg, I2C_MEMADD_SIZE_8BIT,
                                                  data, length, I2C_TIMEOUT_MS));
}

static bool send_command(gy86* dev, uint16_t address, uint8_t command)
{
    return !transfer_failed(dev, HAL_I2C_Master_Transmit(dev->i2c, address, &command, 1u,
                                                         I2C_TIMEOUT_MS));
}

static int16_t big_endian(const uint8_t* bytes)
{
    return (int16_t)(uint16_t)(((uint16_t)bytes[0] << 8) | bytes[1]);
}

/* ---- MPU6050 ------------------------------------------------------------------- */

static bool setup_imu(gy86* dev)
{
    uint8_t who = 0u;
    if (!read_registers(dev, MPU6050_ADDRESS, MPU_WHO_AM_I, &who, 1u))
        return false;
    /* 0x68 on the MPU6050; some clones answer 0x70, 0x72 or 0x98. */
    if (who != 0x68u && who != 0x70u && who != 0x72u && who != 0x98u)
        return false;

    if (!write_register(dev, MPU6050_ADDRESS, MPU_PWR_MGMT_1, 0x80u)) /* reset */
        return false;
    HAL_Delay(100u);

    return write_register(dev, MPU6050_ADDRESS, MPU_PWR_MGMT_1, 0x01u)    /* PLL, gyro X */
        && write_register(dev, MPU6050_ADDRESS, MPU_CONFIG, 0x03u)         /* DLPF 44/42 Hz */
        && write_register(dev, MPU6050_ADDRESS, MPU_SMPLRT_DIV,
                          (uint8_t)(1000u / APP_SAMPLE_RATE_HZ - 1u))
        && write_register(dev, MPU6050_ADDRESS, MPU_GYRO_CONFIG, 0x08u)    /* +-500 dps */
        && write_register(dev, MPU6050_ADDRESS, MPU_ACCEL_CONFIG, 0x08u)   /* +-4 g */
        && write_register(dev, MPU6050_ADDRESS, MPU_USER_CTRL, 0x00u)      /* no aux master */
        && write_register(dev, MPU6050_ADDRESS, MPU_INT_PIN_CFG, 0x12u)    /* bypass, clear on read */
        && write_register(dev, MPU6050_ADDRESS, MPU_INT_ENABLE, 0x01u);    /* data ready */
}

bool gy86_imu_ready(gy86* dev)
{
    if (!dev->imu_ok)
        return false;
    uint8_t status = 0u;
    if (!read_registers(dev, MPU6050_ADDRESS, MPU_INT_STATUS, &status, 1u)) {
        dev->imu_ok = false;
        return false;
    }
    return (status & 0x01u) != 0u;
}

bool gy86_read_imu(gy86* dev, gy86_imu_sample* sample)
{
    uint8_t raw[14];
    if (!read_registers(dev, MPU6050_ADDRESS, MPU_ACCEL_XOUT_H, raw, sizeof raw)) {
        dev->imu_ok = false;
        return false;
    }
    sample->accel[0] = big_endian(&raw[0]);
    sample->accel[1] = big_endian(&raw[2]);
    sample->accel[2] = big_endian(&raw[4]);
    sample->temperature = big_endian(&raw[6]);
    sample->gyro[0] = big_endian(&raw[8]);
    sample->gyro[1] = big_endian(&raw[10]);
    sample->gyro[2] = big_endian(&raw[12]);
    return true;
}

/* ---- HMC5883L ------------------------------------------------------------------ */

static bool setup_mag(gy86* dev)
{
    uint8_t id[3] = { 0u, 0u, 0u };
    if (!read_registers(dev, HMC5883L_ADDRESS, HMC_ID_A, id, sizeof id))
        return false;
    if (id[0] != 'H' || id[1] != '4' || id[2] != '3')
        return false;

    return write_register(dev, HMC5883L_ADDRESS, HMC_CONFIG_A, 0x78u) /* 8 averages, 75 Hz */
        && write_register(dev, HMC5883L_ADDRESS, HMC_CONFIG_B, 0x20u) /* +-1.3 Ga, 1090 LSB/G */
        && write_register(dev, HMC5883L_ADDRESS, HMC_MODE, 0x00u);    /* continuous */
}

bool gy86_read_mag(gy86* dev, int16_t xyz[3])
{
    if (!dev->mag_ok)
        return false;
    uint8_t raw[6];
    if (!read_registers(dev, HMC5883L_ADDRESS, HMC_DATA_X_MSB, raw, sizeof raw)) {
        dev->mag_ok = false;
        return false;
    }
    /* Registers run X, Z, Y: the old code swapped Y and Z here. */
    return scanner_hmc5883l_unpack(raw, xyz);
}

/* ---- MS5611 -------------------------------------------------------------------- */

static bool setup_baro(gy86* dev)
{
    if (!send_command(dev, MS5611_ADDRESS, MS_RESET))
        return false;
    HAL_Delay(3u);

    for (uint8_t i = 0; i < 8u; ++i) {
        uint8_t word[2];
        if (!read_registers(dev, MS5611_ADDRESS, (uint8_t)(MS_PROM_READ + 2u * i), word, 2u))
            return false;
        dev->prom[i] = (uint16_t)(((uint16_t)word[0] << 8) | word[1]);
    }
    if (!scanner_ms5611_prom_valid(dev->prom))
        return false;

    dev->baro_phase = GY86_BARO_IDLE;
    dev->have_d2 = false;
    dev->pressures_since_temperature = 0u;
    return true;
}

typedef enum adc_result { ADC_FAILED, ADC_EMPTY, ADC_OK } adc_result;

static adc_result read_adc(gy86* dev, uint32_t* value)
{
    uint8_t raw[3];
    if (!read_registers(dev, MS5611_ADDRESS, MS_ADC_READ, raw, sizeof raw))
        return ADC_FAILED;
    *value = ((uint32_t)raw[0] << 16) | ((uint32_t)raw[1] << 8) | raw[2];
    return *value != 0u ? ADC_OK : ADC_EMPTY; /* 0: the conversion was interrupted */
}

static bool start_conversion(gy86* dev, uint8_t command, gy86_baro_phase phase, uint32_t now_ms)
{
    if (!send_command(dev, MS5611_ADDRESS, command)) {
        dev->baro_ok = false;
        return false;
    }
    dev->baro_phase = phase;
    dev->baro_started_ms = now_ms;
    return true;
}

bool gy86_poll_baro(gy86* dev, uint32_t now_ms, int32_t* pressure_pa, int32_t* temperature_centi_c)
{
    if (!dev->baro_ok)
        return false;

    if (dev->baro_phase == GY86_BARO_IDLE) {
        const bool temperature = !dev->have_d2 ||
                                 dev->pressures_since_temperature >= MS_TEMPERATURE_EVERY;
        start_conversion(dev, temperature ? MS_CONVERT_D2_4096 : MS_CONVERT_D1_4096,
                         temperature ? GY86_BARO_TEMPERATURE : GY86_BARO_PRESSURE, now_ms);
        return false;
    }

    if ((uint32_t)(now_ms - dev->baro_started_ms) < MS_CONVERSION_MS)
        return false;

    uint32_t value = 0u;
    const gy86_baro_phase phase = dev->baro_phase;
    dev->baro_phase = GY86_BARO_IDLE;
    const adc_result result = read_adc(dev, &value);
    if (result == ADC_FAILED)
        dev->baro_ok = false; /* set up again by gy86_maintain */
    if (result != ADC_OK)
        return false;

    if (phase == GY86_BARO_TEMPERATURE) {
        dev->d2 = value;
        dev->have_d2 = true;
        dev->pressures_since_temperature = 0u;
        start_conversion(dev, MS_CONVERT_D1_4096, GY86_BARO_PRESSURE, now_ms);
        return false;
    }

    dev->d1 = value;
    ++dev->pressures_since_temperature;
    scanner_ms5611_compensate(dev->prom, dev->d1, dev->d2, pressure_pa, temperature_centi_c);
    return true;
}

/* ---- Set-up ---------------------------------------------------------------------- */

bool gy86_init(gy86* dev, I2C_HandleTypeDef* i2c)
{
    memset(dev, 0, sizeof *dev);
    dev->i2c = i2c;

    dev->imu_ok = setup_imu(dev);
    /* The HMC5883L sits behind the MPU6050's bypass switch. */
    dev->mag_ok = dev->imu_ok && setup_mag(dev);
    dev->baro_ok = setup_baro(dev);
    dev->next_retry_ms = HAL_GetTick() + RETRY_PERIOD_MS;
    return dev->imu_ok;
}

void gy86_maintain(gy86* dev, uint32_t now_ms)
{
    if (dev->imu_ok && dev->mag_ok && dev->baro_ok)
        return;
    if ((int32_t)(now_ms - dev->next_retry_ms) < 0)
        return;
    dev->next_retry_ms = now_ms + RETRY_PERIOD_MS;

    if (!dev->imu_ok)
        dev->imu_ok = setup_imu(dev);
    if (dev->imu_ok && !dev->mag_ok)
        dev->mag_ok = setup_mag(dev);
    if (!dev->baro_ok)
        dev->baro_ok = setup_baro(dev);
}
