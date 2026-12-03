#ifndef SENTINEL_PROTOCOL_H
#define SENTINEL_PROTOCOL_H

#include <stddef.h>
#include <stdint.h>

/* Protocol v1 uses fixed-width, explicitly little-endian scalar values. */
#define SENTINEL_U16_WIRE_SIZE 2U
#define SENTINEL_U32_WIRE_SIZE 4U
#define SENTINEL_ALARM_WIRE_SIZE 1U

void sentinel_encode_u16_le(uint16_t value, uint8_t out[2]);
uint16_t sentinel_decode_u16_le(const uint8_t in[2]);
void sentinel_encode_i16_le(int16_t value, uint8_t out[2]);
int16_t sentinel_decode_i16_le(const uint8_t in[2]);
void sentinel_encode_u32_le(uint32_t value, uint8_t out[4]);
uint32_t sentinel_decode_u32_le(const uint8_t in[4]);
int sentinel_decode_alarm(const uint8_t *data, size_t len, uint8_t *active);

#endif
