#include "sentinel/protocol.h"

void sentinel_encode_u16_le(uint16_t value, uint8_t out[2])
{
    out[0] = (uint8_t)(value & 0xffU);
    out[1] = (uint8_t)(value >> 8U);
}

uint16_t sentinel_decode_u16_le(const uint8_t in[2])
{
    return (uint16_t)((uint16_t)in[0] | ((uint16_t)in[1] << 8U));
}

void sentinel_encode_i16_le(int16_t value, uint8_t out[2])
{
    sentinel_encode_u16_le((uint16_t)value, out);
}

int16_t sentinel_decode_i16_le(const uint8_t in[2])
{
    return (int16_t)sentinel_decode_u16_le(in);
}

void sentinel_encode_u32_le(uint32_t value, uint8_t out[4])
{
    out[0] = (uint8_t)(value & 0xffU);
    out[1] = (uint8_t)((value >> 8U) & 0xffU);
    out[2] = (uint8_t)((value >> 16U) & 0xffU);
    out[3] = (uint8_t)(value >> 24U);
}

uint32_t sentinel_decode_u32_le(const uint8_t in[4])
{
    return ((uint32_t)in[0]) | ((uint32_t)in[1] << 8U) |
           ((uint32_t)in[2] << 16U) | ((uint32_t)in[3] << 24U);
}

int sentinel_decode_alarm(const uint8_t *data, size_t len, uint8_t *active)
{
    if (data == NULL || active == NULL || len != SENTINEL_ALARM_WIRE_SIZE || data[0] > 1U) {
        return -1;
    }
    *active = data[0];
    return 0;
}
