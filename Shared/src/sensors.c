#include "scanner/sensors.h"

#include <math.h>

void scanner_accel_to_si(const int16_t raw[3], float out[3])
{
    for (int i = 0; i < 3; ++i)
        out[i] = (float)raw[i] / SCANNER_ACCEL_LSB_PER_G * SCANNER_GRAVITY;
}

void scanner_gyro_to_si(const int16_t raw[3], float out[3])
{
    for (int i = 0; i < 3; ++i)
        out[i] = (float)raw[i] / SCANNER_GYRO_LSB_PER_DPS * (SCANNER_PI / 180.0f);
}

float scanner_mpu6050_temperature(int16_t raw)
{
    return (float)raw / 340.0f + 36.53f;
}

static int16_t big_endian_i16(const uint8_t* bytes)
{
    return (int16_t)(uint16_t)((uint16_t)(bytes[0] << 8) | bytes[1]);
}

bool scanner_hmc5883l_unpack(const uint8_t registers[6], int16_t xyz[3])
{
    xyz[0] = big_endian_i16(&registers[0]); /* X: 0x03, 0x04 */
    xyz[2] = big_endian_i16(&registers[2]); /* Z: 0x05, 0x06 */
    xyz[1] = big_endian_i16(&registers[4]); /* Y: 0x07, 0x08 */

    for (int i = 0; i < 3; ++i)
        if (xyz[i] == SCANNER_HMC5883L_OVERFLOW)
            return false;
    return true;
}

void scanner_axis_map_apply(const scanner_axis_map* map, const float in[3], float out[3])
{
    const float copy[3] = { in[0], in[1], in[2] };
    for (int i = 0; i < 3; ++i)
        out[i] = (float)map->sign[i] * copy[map->source[i] % 3u];
}

const scanner_axis_map scanner_gy86_mag_to_imu = { { 0, 1, 2 }, { -1, -1, -1 } };

void scanner_mag_correction_identity(scanner_mag_correction* correction)
{
    for (int i = 0; i < 3; ++i) {
        correction->offset[i] = 0.0f;
        correction->scale[i] = 1.0f;
    }
}

void scanner_mag_correction_apply(const scanner_mag_correction* correction,
                                  const float raw[3], float out[3])
{
    for (int i = 0; i < 3; ++i)
        out[i] = (raw[i] - correction->offset[i]) * correction->scale[i];
}

bool scanner_mag_correction_from_extents(const float minimum[3], const float maximum[3],
                                         scanner_mag_correction* correction)
{
    float radius[3];
    float average = 0.0f;

    for (int i = 0; i < 3; ++i) {
        radius[i] = (maximum[i] - minimum[i]) * 0.5f;
        if (!(radius[i] > 0.0f))
            return false;
        average += radius[i] / 3.0f;
    }

    for (int i = 0; i < 3; ++i) {
        correction->offset[i] = (maximum[i] + minimum[i]) * 0.5f;
        correction->scale[i] = average / radius[i];
    }
    return true;
}

bool scanner_ms5611_prom_valid(const uint16_t prom[8])
{
    uint16_t words[8];
    for (int i = 0; i < 8; ++i)
        words[i] = prom[i];

    const uint16_t expected = (uint16_t)(words[7] & 0x000Fu);
    words[7] &= 0xFF00u;

    uint32_t remainder = 0;
    for (int count = 0; count < 16; ++count) {
        if ((count & 1) != 0)
            remainder ^= (uint16_t)(words[count >> 1] & 0x00FFu);
        else
            remainder ^= (uint16_t)(words[count >> 1] >> 8);

        for (int bit = 8; bit > 0; --bit)
            remainder = (remainder & 0x8000u) != 0u ? (remainder << 1) ^ 0x3000u : remainder << 1;
    }
    remainder = (remainder >> 12) & 0x000Fu;

    /* All-zero or all-one PROMs pass the CRC but mean no sensor. */
    bool all_zero = true;
    bool all_ones = true;
    for (int i = 0; i < 8; ++i) {
        all_zero = all_zero && prom[i] == 0u;
        all_ones = all_ones && prom[i] == 0xFFFFu;
    }

    return !all_zero && !all_ones && remainder == expected;
}

void scanner_ms5611_compensate(const uint16_t prom[8], uint32_t d1, uint32_t d2,
                               int32_t* pressure_pa, int32_t* temperature_centi_c)
{
    /* prom[1..6] are the datasheet's C1..C6. */
    const int64_t c1 = prom[1];
    const int64_t c2 = prom[2];
    const int64_t c3 = prom[3];
    const int64_t c4 = prom[4];
    const int64_t c5 = prom[5];
    const int64_t c6 = prom[6];

    const int64_t dt = (int64_t)d2 - c5 * 256;
    int64_t temp = 2000 + dt * c6 / 8388608;
    int64_t off = c2 * 65536 + c4 * dt / 128;
    int64_t sens = c1 * 32768 + c3 * dt / 256;

    if (temp < 2000) {
        const int64_t t2 = dt * dt / 2147483648LL;
        int64_t off2 = 5 * (temp - 2000) * (temp - 2000) / 2;
        int64_t sens2 = 5 * (temp - 2000) * (temp - 2000) / 4;
        if (temp < -1500) {
            off2 += 7 * (temp + 1500) * (temp + 1500);
            sens2 += 11 * (temp + 1500) * (temp + 1500) / 2;
        }
        temp -= t2;
        off -= off2;
        sens -= sens2;
    }

    *pressure_pa = (int32_t)(((int64_t)d1 * sens / 2097152 - off) / 32768);
    *temperature_centi_c = (int32_t)temp;
}

float scanner_pressure_altitude(float pressure_pa, float reference_pa)
{
    if (!(pressure_pa > 0.0f) || !(reference_pa > 0.0f))
        return 0.0f;
    return 44330.0f * (1.0f - powf(pressure_pa / reference_pa, 0.190295f));
}
