/* K1 bluetooth — numbers in packets: the management interface, L2CAP, ATT (little endian), SDP and AVDTP (big endian). */
#ifndef K1_BLUETOOTH_BAJTY_H
#define K1_BLUETOOTH_BAJTY_H

#include <stdint.h>

static inline uint16_t le16(const uint8_t *b)
{
    return (uint16_t)(b[0] | b[1] << 8);
}
static inline uint32_t le32(const uint8_t *b)
{
    return (uint32_t)b[0] | (uint32_t)b[1] << 8 | (uint32_t)b[2] << 16 | (uint32_t)b[3] << 24;
}
static inline void do_le16(uint8_t *b, unsigned v)
{
    b[0] = (uint8_t)v;
    b[1] = (uint8_t)(v >> 8);
}
static inline uint16_t be16(const uint8_t *b)
{
    return (uint16_t)(b[0] << 8 | b[1]);
}
static inline uint32_t be32(const uint8_t *b)
{
    return (uint32_t)b[0] << 24 | (uint32_t)b[1] << 16 | (uint32_t)b[2] << 8 | (uint32_t)b[3];
}
static inline void do_be16(uint8_t *b, unsigned v)
{
    b[0] = (uint8_t)(v >> 8);
    b[1] = (uint8_t)v;
}
static inline void do_be32(uint8_t *b, uint32_t v)
{
    do_be16(b, v >> 16);
    do_be16(b + 2, v & 0xFFFF);
}

#endif
